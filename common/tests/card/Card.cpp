#include "Card.h"

#include <vulkan/vulkan.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <stdexcept>

namespace card
{
namespace
{
constexpr VkFormat DEPTH = VK_FORMAT_D32_SFLOAT;
constexpr VkFormat COLOUR = VK_FORMAT_R32G32B32A32_SFLOAT;
constexpr std::uint32_t ROWS_SET = 0, PICTURES_SET = 1, SEEN_SET = 2, MOST_PICTURES = 12;
constexpr std::uint32_t MOST_BARE = 32; // Pictures that share one sampler.
constexpr VkShaderStageFlags BOTH = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

void Must(VkResult result, const char* what)
{
    if (result != VK_SUCCESS)
        throw std::runtime_error(std::string(what) + ": Vulkan says " + std::to_string(result));
}

// What the last draw of a pass left set.
struct Bound
{
    VkPipeline pipeline = VK_NULL_HANDLE;
    VkBuffer rows = VK_NULL_HANDLE;
};

using Step = std::function<void(VkCommandBuffer, Bound&)>;

struct Buffer
{
    VkBuffer buffer = VK_NULL_HANDLE;
    void* memory = nullptr;
};

struct Image
{
    VkImage image = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
};

struct Target
{
    Image depth, colour;
    std::uint32_t width = 0, height = 0;
    VkRenderPass pass = VK_NULL_HANDLE;
    VkFramebuffer frame = VK_NULL_HANDLE;
};

class Real final : public Card
{
public:
    explicit Real(const std::string& f) : folder(f)
    {
        VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
        app.apiVersion = VK_API_VERSION_1_1;
        std::uint32_t count = 0;
        vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr);
        std::vector<VkExtensionProperties> known(count);
        vkEnumerateInstanceExtensionProperties(nullptr, &count, known.data());
        std::vector<const char*> wanted;
        VkInstanceCreateInfo info{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
        info.pApplicationInfo = &app;
#ifdef VK_KHR_portability_enumeration // Without it a Mac hides its card.
        for (const VkExtensionProperties& e : known)
            if (std::strcmp(e.extensionName, VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME) == 0)
            {
                wanted.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
                info.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
            }
#endif
        info.enabledExtensionCount = static_cast<std::uint32_t>(wanted.size());
        info.ppEnabledExtensionNames = wanted.data();
        KeepDriver(info);
        Must(vkCreateInstance(&info, nullptr, &instance), "no Vulkan");
        try
        {
            Start();
        }
        catch (...)
        {
            End();
            throw;
        }
    }
    ~Real() override { End(); }

    std::string Name() const override { return properties.deviceName; }

    bool Render(std::uint32_t width, std::uint32_t height, const Rectangle& to, const std::vector<Draw>& draws,
                std::vector<float>* colour, std::vector<float>& depth, std::string& error, std::vector<float>* alpha,
                const float* ground) override
    {
        return Try(error,
                   [&]
                   {
                       const Target t = MakeTarget(width, height, colour != nullptr);
                       const std::size_t pixels = std::size_t{width} * height;
                       const Buffer deep = MakeBuffer(pixels * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT);
                       const Buffer seen = MakeBuffer(colour ? pixels * 16 : 0, VK_BUFFER_USAGE_TRANSFER_DST_BIT);
                       std::vector<Step> steps;
                       bool covers = true;
                       for (const Draw& d : draws)
                       {
                           steps.push_back(Prepare(d, colour != nullptr, d.laid, 0));
                           covers = covers && d.laid == Laid::Covers;
                       }
                       Run(
                           [&](VkCommandBuffer c)
                           {
                               Pass(c, t, to, steps, 1, ground ? *ground : covers ? -1.0f : 0.0f);
                               Copy(c, t.depth, VK_IMAGE_ASPECT_DEPTH_BIT, width, height, deep);
                               if (colour)
                                   Copy(c, t.colour, VK_IMAGE_ASPECT_COLOR_BIT, width, height, seen);
                           });
                       const float* z = static_cast<const float*>(deep.memory);
                       depth.assign(z, z + pixels);
                       if (!colour)
                           return;
                       const float* four = static_cast<const float*>(seen.memory);
                       colour->resize(pixels * 3);
                       if (alpha)
                           alpha->resize(pixels);
                       for (std::size_t i = 0; i < pixels; ++i)
                       {
                           const bool empty = !ground && !covers && !(z[i] < 1);
                           for (std::size_t k = 0; k < 3; ++k)
                               (*colour)[3 * i + k] = empty ? -1 : four[4 * i + k];
                           if (alpha)
                               (*alpha)[i] = four[4 * i + 3];
                       }
                   });
    }

    bool Corners(const Draw& draw, std::uint32_t floats, std::vector<float>& seen, std::string& error) override
    {
        return Try(error,
                   [&]
                   {
                       Draw d = draw;
                       d.points = true;
                       d.pixel.clear();
                       const std::size_t count =
                           std::size_t{d.mesh->Rows()} * (d.copies ? d.copies->Rows() : 1) * floats;
                       Buffer out;
                       const Step step = Prepare(d, false, Laid::Covers, count * 4, &out);
                       const Target t = MakeTarget(4, 4, false);
                       Run([&](VkCommandBuffer c) { Pass(c, t, {0, 0, 4, 4}, {step}, 1); });
                       seen.resize(count);
                       std::memcpy(seen.data(), out.memory, count * 4);
                   });
    }

    bool Time(std::uint32_t width, std::uint32_t height, const Draw& draw, bool colour, double& nanoseconds,
              std::string& error) override
    {
        return Try(error,
                   [&]
                   {
                       const Target t = MakeTarget(width, height, colour);
                       const Step step = Prepare(draw, colour, Laid::Adds, 0);
                       constexpr std::uint32_t TIMES = 200;
                       nanoseconds = Measure(t, {step}, TIMES).card / TIMES;
                   });
    }

    bool TimeAll(std::uint32_t width, std::uint32_t height, const std::vector<Draw>& draws, Spent& spent,
                 std::string& error) override
    {
        return Try(error,
                   [&]
                   {
                       const Target t = MakeTarget(width, height, true);
                       std::vector<Step> steps;
                       for (const Draw& d : draws)
                           steps.push_back(Prepare(d, true, d.laid, 0));
                       spent = Measure(t, steps, 1);
                   });
    }

private:
    // For all steps, so many times in one pass, less an empty pass.
    Spent Measure(const Target& t, const std::vector<Step>& steps, std::uint32_t times)
    {
        if (!clock)
            throw std::runtime_error("this card has no clock");
        VkQueryPoolCreateInfo info{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
        info.queryType = VK_QUERY_TYPE_TIMESTAMP;
        info.queryCount = 2;
        VkQueryPool pool;
        Must(vkCreateQueryPool(device, &info, nullptr, &pool), "a clock");
        Later([=] { vkDestroyQueryPool(device, pool, nullptr); });
        const auto once = [&](std::uint32_t so)
        {
            Spent spent;
            spent.processor = Run(
                [&](VkCommandBuffer c)
                {
                    vkCmdResetQueryPool(c, pool, 0, 2);
                    vkCmdWriteTimestamp(c, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, pool, 0);
                    Pass(c, t, {0, 0, t.width, t.height}, steps, so);
                    vkCmdWriteTimestamp(c, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, pool, 1);
                });
            std::uint64_t at[2] = {};
            Must(vkGetQueryPoolResults(device, pool, 0, 2, sizeof(at), at, 8,
                                       VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT),
                 "a clock");
            spent.card = static_cast<double>(at[1] - at[0]) * static_cast<double>(properties.limits.timestampPeriod);
            return spent;
        };
        // Other programs use the card too, and can only make it slower: so the quickest of many counts.
        const auto quickest = [&](std::uint32_t so)
        {
            Spent best{1e30, 1e30};
            for (int i = 0; i < 15; ++i)
            {
                const Spent now = once(so);
                best = {std::min(best.card, now.card), std::min(best.processor, now.processor)};
            }
            return best;
        };
        once(times);
        const Spent full = quickest(times), empty = quickest(0);
        return {full.card - empty.card, full.processor - empty.processor};
    }

    // One instance is never ended, so that the driver stays loaded until the program ends. A driver keeps some memory
    // for itself, which the software card of Linux does not give back when it is unloaded. The leak checker then takes
    // that for a leak of ours. As long as the driver is there, its own memory is seen to be in use.
    static void KeepDriver(const VkInstanceCreateInfo& info)
    {
        static const VkInstance kept = [&]
        {
            VkInstance made = VK_NULL_HANDLE;
            return vkCreateInstance(&info, nullptr, &made) == VK_SUCCESS ? made : VK_NULL_HANDLE;
        }();
        static_cast<void>(kept);
    }

    void Start()
    {
        std::uint32_t count = 0;
        vkEnumeratePhysicalDevices(instance, &count, nullptr);
        std::vector<VkPhysicalDevice> cards(count);
        if (count > 0)
            vkEnumeratePhysicalDevices(instance, &count, cards.data());
        if (cards.empty())
            throw std::runtime_error("no graphics card");
        physical = cards[0];
        vkGetPhysicalDeviceProperties(physical, &properties);
        vkGetPhysicalDeviceMemoryProperties(physical, &memories);
        VkPhysicalDeviceFeatures has{}, use{};
        vkGetPhysicalDeviceFeatures(physical, &has);
        use.samplerAnisotropy = has.samplerAnisotropy;
        use.textureCompressionBC = has.textureCompressionBC;
        use.vertexPipelineStoresAndAtomics = writes = has.vertexPipelineStoresAndAtomics;
        anisotropy = has.samplerAnisotropy;
        blocks = has.textureCompressionBC;

        vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, nullptr);
        std::vector<VkQueueFamilyProperties> families(count);
        vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, families.data());
        std::uint32_t family = 0;
        while (family < count && !(families[family].queueFlags & VK_QUEUE_GRAPHICS_BIT))
            ++family;
        if (family == count)
            throw std::runtime_error("the card cannot draw");
        clock = families[family].timestampValidBits == 64;

        // A card that is not fully Vulkan, such as a Mac's, wants to hear that we know that.
        vkEnumerateDeviceExtensionProperties(physical, nullptr, &count, nullptr);
        std::vector<VkExtensionProperties> known(count);
        vkEnumerateDeviceExtensionProperties(physical, nullptr, &count, known.data());
        std::vector<const char*> wanted;
        for (const VkExtensionProperties& e : known)
            if (std::strcmp(e.extensionName, "VK_KHR_portability_subset") == 0)
                wanted.push_back("VK_KHR_portability_subset");

        const float first = 1;
        VkDeviceQueueCreateInfo queues{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
        queues.queueFamilyIndex = family;
        queues.queueCount = 1;
        queues.pQueuePriorities = &first;
        VkDeviceCreateInfo info{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
        info.queueCreateInfoCount = 1;
        info.pQueueCreateInfos = &queues;
        info.enabledExtensionCount = static_cast<std::uint32_t>(wanted.size());
        info.ppEnabledExtensionNames = wanted.data();
        info.pEnabledFeatures = &use;
        Must(vkCreateDevice(physical, &info, nullptr, &device), "the card");
        vkGetDeviceQueue(device, family, 0, &queue);

        VkCommandPoolCreateInfo pool{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        pool.queueFamilyIndex = family;
        Must(vkCreateCommandPool(device, &pool, nullptr, &commands), "commands");

        passes[0] = MakePass(false);
        passes[1] = MakePass(true);
        MakeLayouts();
    }

    VkRenderPass MakePass(bool colour)
    {
        VkAttachmentDescription all[2] = {};
        for (VkAttachmentDescription& a : all)
        {
            a.samples = VK_SAMPLE_COUNT_1_BIT;
            a.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
            a.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            a.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            a.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            a.finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        }
        all[0].format = DEPTH;
        all[1].format = COLOUR;
        const VkAttachmentReference deep{0, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
        const VkAttachmentReference seen{1, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
        VkSubpassDescription sub{};
        sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        sub.pDepthStencilAttachment = &deep;
        sub.colorAttachmentCount = colour ? 1 : 0;
        sub.pColorAttachments = &seen;
        VkSubpassDependency after{};
        after.dstSubpass = VK_SUBPASS_EXTERNAL;
        after.srcStageMask = VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        after.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        after.dstStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT;
        after.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        VkRenderPassCreateInfo info{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
        info.attachmentCount = colour ? 2 : 1;
        info.pAttachments = all;
        info.subpassCount = 1;
        info.pSubpasses = &sub;
        info.dependencyCount = 1;
        info.pDependencies = &after;
        VkRenderPass pass;
        Must(vkCreateRenderPass(device, &info, nullptr, &pass), "a pass");
        return pass;
    }

    void MakeLayouts()
    {
        // The rows, the pictures, and what a "seen_" vertex half writes.
        const VkDescriptorType types[3] = {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                                           VK_DESCRIPTOR_TYPE_STORAGE_BUFFER};
        for (std::uint32_t i = 0; i < 3; ++i)
        {
            VkDescriptorSetLayoutBinding bindings[MOST_PICTURES] = {};
            for (std::uint32_t k = 0; k < MOST_PICTURES; ++k)
            {
                bindings[k].binding = k;
                bindings[k].descriptorType = types[i];
                bindings[k].descriptorCount = 1;
                bindings[k].stageFlags = i == SEEN_SET ? VkShaderStageFlags{VK_SHADER_STAGE_VERTEX_BIT} : BOTH;
            }
            VkDescriptorSetLayoutCreateInfo info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
            info.bindingCount = i == PICTURES_SET ? MOST_PICTURES : 1;
            info.pBindings = bindings;
            Must(vkCreateDescriptorSetLayout(device, &info, nullptr, &sets[i]), "a layout");
        }
        // The pictures once more, with one sampler for all.
        VkDescriptorSetLayoutBinding bare[MOST_BARE + 1] = {};
        for (std::uint32_t k = 0; k <= MOST_BARE; ++k)
            bare[k] = {k, k == 0 ? VK_DESCRIPTOR_TYPE_SAMPLER : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1,
                       VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
        VkDescriptorSetLayoutCreateInfo pictures{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        pictures.bindingCount = MOST_BARE + 1;
        pictures.pBindings = bare;
        Must(vkCreateDescriptorSetLayout(device, &pictures, nullptr, &barePictures), "a layout");
        const VkPushConstantRange push{BOTH, 0, 128};
        VkPipelineLayoutCreateInfo info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        info.setLayoutCount = 3;
        info.pushConstantRangeCount = 1;
        info.pPushConstantRanges = &push;
        for (const bool oneSampler : {false, true})
        {
            const std::array<VkDescriptorSetLayout, 3> with = SetsFor(oneSampler);
            info.pSetLayouts = with.data();
            Must(vkCreatePipelineLayout(device, &info, nullptr, &layouts[oneSampler]), "a layout");
        }
    }

    std::array<VkDescriptorSetLayout, 3> SetsFor(bool oneSampler) const
    {
        return {sets[ROWS_SET], oneSampler ? barePictures : sets[PICTURES_SET], sets[SEEN_SET]};
    }

    void End()
    {
        Tidy();
        if (device)
        {
            for (VkPipelineLayout l : layouts)
                vkDestroyPipelineLayout(device, l, nullptr);
            vkDestroyDescriptorSetLayout(device, barePictures, nullptr);
            for (VkDescriptorSetLayout s : sets)
                vkDestroyDescriptorSetLayout(device, s, nullptr);
            for (VkRenderPass p : passes)
                vkDestroyRenderPass(device, p, nullptr);
            vkDestroyCommandPool(device, commands, nullptr);
            vkDestroyDevice(device, nullptr);
        }
        if (instance)
            vkDestroyInstance(instance, nullptr);
    }

    // What one call made goes away at its end, the last first.
    void Later(std::function<void()> f) { tidy.push_back(std::move(f)); }
    void Tidy()
    {
        while (!tidy.empty())
        {
            tidy.back()();
            tidy.pop_back();
        }
        pipelines.clear();
        meshes.clear();
        loaded.clear();
        shared.clear();
    }
    template <class F> bool Try(std::string& error, F f)
    {
        bool good = true;
        try
        {
            f();
        }
        catch (const std::exception& e)
        {
            error = e.what();
            good = false;
        }
        Tidy();
        return good;
    }

    VkDeviceMemory Take(const VkMemoryRequirements& needs, VkMemoryPropertyFlags flags)
    {
        for (std::uint32_t i = 0; i < memories.memoryTypeCount; ++i)
            if ((needs.memoryTypeBits >> i & 1) && (memories.memoryTypes[i].propertyFlags & flags) == flags)
            {
                VkMemoryAllocateInfo info{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
                info.allocationSize = needs.size;
                info.memoryTypeIndex = i;
                VkDeviceMemory memory;
                Must(vkAllocateMemory(device, &info, nullptr, &memory), "memory");
                Later([=] { vkFreeMemory(device, memory, nullptr); });
                return memory;
            }
        throw std::runtime_error("no such memory on this card");
    }

    Buffer MakeBuffer(std::size_t bytes, VkBufferUsageFlags usage, const void* content = nullptr)
    {
        VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        info.size = std::max<std::size_t>(bytes, 16);
        info.usage = usage;
        Buffer b;
        Must(vkCreateBuffer(device, &info, nullptr, &b.buffer), "a buffer");
        const VkBuffer made = b.buffer;
        Later([=] { vkDestroyBuffer(device, made, nullptr); });
        VkMemoryRequirements needs;
        vkGetBufferMemoryRequirements(device, b.buffer, &needs);
        const VkDeviceMemory memory =
            Take(needs, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        Must(vkBindBufferMemory(device, b.buffer, memory, 0), "a buffer");
        Must(vkMapMemory(device, memory, 0, VK_WHOLE_SIZE, 0, &b.memory), "a buffer");
        if (content && bytes > 0)
            std::memcpy(b.memory, content, bytes);
        return b;
    }

    Image MakeImage(VkFormat format, std::uint32_t width, std::uint32_t height, std::uint32_t levels,
                    VkImageUsageFlags usage, bool cube = false)
    {
        VkImageCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        info.imageType = VK_IMAGE_TYPE_2D;
        info.format = format;
        info.extent = {width, height, 1};
        info.mipLevels = levels;
        info.arrayLayers = cube ? 6 : 1;
        info.flags = cube ? VkImageCreateFlags{VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT} : 0;
        info.samples = VK_SAMPLE_COUNT_1_BIT;
        info.usage = usage;
        Image i;
        Must(vkCreateImage(device, &info, nullptr, &i.image), "a picture");
        const VkImage made = i.image;
        Later([=] { vkDestroyImage(device, made, nullptr); });
        VkMemoryRequirements needs;
        vkGetImageMemoryRequirements(device, i.image, &needs);
        Must(vkBindImageMemory(device, i.image, Take(needs, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT), 0), "a picture");
        VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        view.image = i.image;
        view.viewType = cube ? VK_IMAGE_VIEW_TYPE_CUBE : VK_IMAGE_VIEW_TYPE_2D;
        view.format = format;
        view.subresourceRange = {format == DEPTH ? VkImageAspectFlags{VK_IMAGE_ASPECT_DEPTH_BIT}
                                                 : VkImageAspectFlags{VK_IMAGE_ASPECT_COLOR_BIT},
                                 0, levels, 0, info.arrayLayers};
        Must(vkCreateImageView(device, &view, nullptr, &i.view), "a picture");
        const VkImageView seen = i.view;
        Later([=] { vkDestroyImageView(device, seen, nullptr); });
        return i;
    }

    Target MakeTarget(std::uint32_t width, std::uint32_t height, bool colour)
    {
        Target t;
        t.width = width;
        t.height = height;
        t.pass = passes[colour];
        t.depth = MakeImage(DEPTH, width, height, 1,
                            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
        if (colour)
            t.colour = MakeImage(COLOUR, width, height, 1,
                                 VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
        const VkImageView views[2] = {t.depth.view, t.colour.view};
        VkFramebufferCreateInfo frame{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        frame.renderPass = t.pass;
        frame.attachmentCount = colour ? 2 : 1;
        frame.pAttachments = views;
        frame.width = width;
        frame.height = height;
        frame.layers = 1;
        Must(vkCreateFramebuffer(device, &frame, nullptr, &t.frame), "a place to draw");
        const VkFramebuffer made = t.frame;
        Later([=] { vkDestroyFramebuffer(device, made, nullptr); });
        return t;
    }

    static void Pass(VkCommandBuffer c, const Target& t, const Rectangle& to, const std::vector<Step>& steps,
                     std::uint32_t times, float ground = -1)
    {
        VkClearValue empty[2] = {};
        empty[0].depthStencil.depth = 1;
        for (float& x : empty[1].color.float32)
            x = ground;
        VkRenderPassBeginInfo begin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        begin.renderPass = t.pass;
        begin.framebuffer = t.frame;
        begin.renderArea.extent = {t.width, t.height};
        begin.clearValueCount = 2;
        begin.pClearValues = empty;
        vkCmdBeginRenderPass(c, &begin, VK_SUBPASS_CONTENTS_INLINE);
        // Half a pixel to the right and down, and up is up. The scissor keeps the half pixel inside the rectangle.
        const float wide = static_cast<float>(to.width), high = static_cast<float>(to.height);
        const VkViewport viewport{
            static_cast<float>(to.x) + 0.5f, static_cast<float>(to.y) + 0.5f + high, wide, -high, 0, 1};
        const VkRect2D scissor{{to.x, to.y}, {to.width, to.height}};
        vkCmdSetViewport(c, 0, 1, &viewport);
        vkCmdSetScissor(c, 0, 1, &scissor);
        Bound bound;
        for (std::uint32_t i = 0; i < times; ++i)
            for (const Step& step : steps)
                step(c, bound);
        vkCmdEndRenderPass(c);
    }

    static void Copy(VkCommandBuffer c, const Image& from, VkImageAspectFlags what, std::uint32_t width,
                     std::uint32_t height, const Buffer& to)
    {
        VkBufferImageCopy copy{};
        copy.imageSubresource = {what, 0, 0, 1};
        copy.imageExtent = {width, height, 1};
        vkCmdCopyImageToBuffer(c, from.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, to.buffer, 1, &copy);
    }

    // Gives how long the processor was busy with it, in nanoseconds.
    template <class F> double Run(F f)
    {
        VkCommandBufferAllocateInfo info{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        info.commandPool = commands;
        info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        info.commandBufferCount = 1;
        VkCommandBuffer c;
        Must(vkAllocateCommandBuffers(device, &info, &c), "commands");
        Later([=] { vkFreeCommandBuffers(device, commands, 1, &c); });
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        const auto start = std::chrono::steady_clock::now();
        Must(vkBeginCommandBuffer(c, &begin), "commands");
        f(c);
        VkMemoryBarrier seen{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
        seen.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_SHADER_WRITE_BIT;
        seen.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
        vkCmdPipelineBarrier(c, VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_VERTEX_SHADER_BIT,
                             VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &seen, 0, nullptr, 0, nullptr);
        Must(vkEndCommandBuffer(c), "commands");
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &c;
        Must(vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE), "drawing");
        const std::chrono::duration<double, std::nano> busy = std::chrono::steady_clock::now() - start;
        Must(vkQueueWaitIdle(queue), "drawing");
        return busy.count();
    }

    VkShaderModule Shader(const std::string& name)
    {
        std::ifstream file(folder + "/" + name + ".spv", std::ios::binary);
        const std::vector<char> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        if (bytes.empty())
            throw std::runtime_error("no shader " + name);
        std::vector<std::uint32_t> words(bytes.size() / 4);
        std::memcpy(words.data(), bytes.data(), words.size() * 4);
        VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        info.codeSize = words.size() * 4;
        info.pCode = words.data();
        VkShaderModule module;
        Must(vkCreateShaderModule(device, &info, nullptr, &module), name.c_str());
        Later([=] { vkDestroyShaderModule(device, module, nullptr); });
        return module;
    }

    // What draws of one call have in common is made once.
    template <class K, class V, class F> static const V& Once(std::map<K, V>& made, const K& key, F make)
    {
        const auto found = made.find(key);
        return found != made.end() ? found->second : made.emplace(key, make()).first->second;
    }

    VkPipeline Pipeline(const Draw& d, bool colour, Laid laid)
    {
        std::string key = d.vertex + " " + d.pixel;
        for (const std::uint32_t x : {std::uint32_t{colour}, static_cast<std::uint32_t>(laid), std::uint32_t{d.backs},
                                      std::uint32_t{d.writesDepth}, std::uint32_t{d.points},
                                      std::uint32_t{d.mesh->strip}, std::uint32_t{d.oneSampler}, d.constant})
            key += " " + std::to_string(x);
        for (const Mesh* m : {d.mesh, d.copies})
        {
            key += m ? " of " + std::to_string(m->rowBytes) : " none";
            for (const Value& v : m ? m->values : std::vector<Value>())
                key +=
                    " " + std::to_string(v.location) + ":" + std::to_string(v.floats) + ":" + std::to_string(v.offset);
        }
        if (d.points)
            key += " " + std::to_string(d.mesh->Rows());
        return Once(pipelines, key, [&] { return MakePipeline(d, colour, laid); });
    }

    VkPipeline MakePipeline(const Draw& d, bool colour, Laid laid)
    {
        VkPipelineShaderStageCreateInfo stages[2] = {{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO},
                                                     {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}};
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
        stages[0].module = Shader(d.vertex);
        stages[0].pName = "main";
        // A "seen_" vertex half wants to know how many rows one copy has.
        const std::uint32_t corners = d.mesh->Rows();
        const VkSpecializationMapEntry entry{0, 0, sizeof(corners)};
        const VkSpecializationInfo told{1, &entry, sizeof(corners), &corners};
        if (d.points)
            stages[0].pSpecializationInfo = &told;
        const VkSpecializationInfo constant{1, &entry, sizeof(d.constant), &d.constant};
        if (!d.pixel.empty())
        {
            stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
            stages[1].module = Shader(d.pixel);
            stages[1].pName = "main";
            stages[1].pSpecializationInfo = &constant;
        }

        static const VkFormat floats[] = {VK_FORMAT_R32_SFLOAT,         VK_FORMAT_R32G32_SFLOAT,
                                          VK_FORMAT_R32G32B32_SFLOAT,   VK_FORMAT_R32G32B32A32_SFLOAT,
                                          VK_FORMAT_R16G16B16A16_SNORM, VK_FORMAT_R16G16B16A16_UNORM,
                                          VK_FORMAT_R8G8B8A8_SNORM};
        std::vector<VkVertexInputBindingDescription> rows{{0, d.mesh->rowBytes, VK_VERTEX_INPUT_RATE_VERTEX}};
        if (d.copies)
            rows.push_back({1, d.copies->rowBytes, VK_VERTEX_INPUT_RATE_INSTANCE});
        std::vector<VkVertexInputAttributeDescription> values;
        for (const VkVertexInputBindingDescription& row : rows)
            for (const Value& v : (row.binding == 0 ? d.mesh : d.copies)->values)
                values.push_back(
                    {v.location, row.binding, v.floats > 0 ? floats[v.floats - 1] : VK_FORMAT_R8G8B8A8_UINT, v.offset});
        VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        input.vertexBindingDescriptionCount = static_cast<std::uint32_t>(rows.size());
        input.pVertexBindingDescriptions = rows.data();
        input.vertexAttributeDescriptionCount = static_cast<std::uint32_t>(values.size());
        input.pVertexAttributeDescriptions = values.data();
        VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        assembly.topology = d.points        ? VK_PRIMITIVE_TOPOLOGY_POINT_LIST
                            : d.mesh->strip ? VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP
                                            : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        viewport.viewportCount = viewport.scissorCount = 1;
        VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        raster.polygonMode = VK_POLYGON_MODE_FILL;
        raster.cullMode = d.backs ? VK_CULL_MODE_NONE : VK_CULL_MODE_BACK_BIT;
        raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        raster.lineWidth = 1;
        VkPipelineMultisampleStateCreateInfo samples{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        VkPipelineDepthStencilStateCreateInfo depth{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
        depth.depthTestEnable = VK_TRUE;
        depth.depthWriteEnable = d.writesDepth;
        depth.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
        VkPipelineColorBlendAttachmentState mix{};
        mix.blendEnable = laid != Laid::Covers;
        mix.colorBlendOp = laid == Laid::Brightest ? VK_BLEND_OP_MAX : VK_BLEND_OP_ADD;
        mix.srcColorBlendFactor = laid == Laid::Adds      ? VK_BLEND_FACTOR_ONE
                                  : laid == Laid::Darkens ? VK_BLEND_FACTOR_DST_COLOR
                                                          : VK_BLEND_FACTOR_SRC_ALPHA;
        mix.dstColorBlendFactor =
            laid == Laid::Mixes || laid == Laid::Darkens ? VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA : VK_BLEND_FACTOR_ONE;
        mix.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE; // The alpha of the last draw stays.
        mix.colorWriteMask =
            VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        VkPipelineColorBlendStateCreateInfo blend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        blend.attachmentCount = 1;
        blend.pAttachments = &mix;
        const VkDynamicState changing[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dynamic.dynamicStateCount = 2;
        dynamic.pDynamicStates = changing;

        VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        info.stageCount = d.pixel.empty() ? 1 : 2;
        info.pStages = stages;
        info.pVertexInputState = &input;
        info.pInputAssemblyState = &assembly;
        info.pViewportState = &viewport;
        info.pRasterizationState = &raster;
        info.pMultisampleState = &samples;
        info.pDepthStencilState = &depth;
        info.pColorBlendState = colour ? &blend : nullptr;
        info.pDynamicState = &dynamic;
        info.layout = layouts[d.oneSampler];
        info.renderPass = passes[colour];
        VkPipeline pipeline;
        Must(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline), "a pipeline");
        Later([=] { vkDestroyPipeline(device, pipeline, nullptr); });
        return pipeline;
    }

    VkDescriptorImageInfo Load(const Picture& p)
    {
        const bool loose = p.kind == Kind::Bytes || p.kind == Kind::Floats;
        if (!loose && !blocks)
            throw std::runtime_error("this card cannot read DXT");
        static const VkFormat formats[] = {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R32G32B32A32_SFLOAT,
                                           VK_FORMAT_BC1_RGBA_UNORM_BLOCK, VK_FORMAT_BC2_UNORM_BLOCK,
                                           VK_FORMAT_BC3_UNORM_BLOCK};
        const Image image = MakeImage(formats[static_cast<int>(p.kind)], p.width, p.height, p.levels,
                                      VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, p.cube);
        const std::uint32_t sides = p.cube ? 6 : 1;
        const Buffer bytes = MakeBuffer(p.bytes.size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, p.bytes.data());
        std::vector<VkBufferImageCopy> copies;
        std::size_t at = 0;
        for (std::uint32_t level = 0; level < p.levels; ++level)
        {
            VkBufferImageCopy copy{};
            copy.bufferOffset = at;
            copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, level, 0, 1};
            copy.imageExtent = {std::max(1u, p.width >> level), std::max(1u, p.height >> level), 1};
            for (; copy.imageSubresource.baseArrayLayer < sides; ++copy.imageSubresource.baseArrayLayer)
                copies.push_back(copy);
            const std::size_t w = copy.imageExtent.width, h = copy.imageExtent.height;
            at += loose ? w * h * (p.kind == Kind::Bytes ? 4 : 16)
                        : (w + 3) / 4 * ((h + 3) / 4) * (p.kind == Kind::Dxt1 ? 8 : 16);
        }
        if (at > p.bytes.size())
            throw std::runtime_error("a picture with too few bytes");
        Run(
            [&](VkCommandBuffer c)
            {
                VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
                b.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
                b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
                b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                b.image = image.image;
                b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, p.levels, 0, sides};
                vkCmdPipelineBarrier(c, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0,
                                     nullptr, 0, nullptr, 1, &b);
                vkCmdCopyBufferToImage(c, bytes.buffer, image.image, b.newLayout,
                                       static_cast<std::uint32_t>(copies.size()), copies.data());
                b.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
                b.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
                b.oldLayout = b.newLayout;
                b.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                vkCmdPipelineBarrier(c, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0,
                                     nullptr, 0, nullptr, 1, &b);
            });
        VkSamplerCreateInfo info{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
        const bool smooth = p.kind != Kind::Floats || p.smooth;
        info.magFilter = info.minFilter = smooth ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
        info.mipmapMode = smooth ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
        info.addressModeU = info.addressModeV = info.addressModeW =
            p.repeats ? VK_SAMPLER_ADDRESS_MODE_REPEAT : VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        info.maxLod = VK_LOD_CLAMP_NONE;
        info.anisotropyEnable = anisotropy && p.onEdge > 1;
        info.maxAnisotropy = std::min(p.onEdge, properties.limits.maxSamplerAnisotropy);
        VkSampler sampler;
        Must(vkCreateSampler(device, &info, nullptr, &sampler), "a sampler");
        Later([=] { vkDestroySampler(device, sampler, nullptr); });
        return {sampler, image.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    }

    // Makes all that a draw needs, and gives back what draws it. `seen`: bytes for a "seen_" vertex half to write in.
    Step Prepare(const Draw& d, bool colour, Laid laid, std::size_t seen, Buffer* out = nullptr)
    {
        if (d.points && !writes)
            throw std::runtime_error("this card cannot write from a vertex shader");
        const VkPipeline pipeline = Pipeline(d, colour, laid);
        const Mesh& m = *d.mesh;
        const auto load = [&](const Mesh& what)
        {
            return Once(
                meshes, &what,
                [&]
                {
                    return std::array<Buffer, 2>{
                        MakeBuffer(what.rows.size(), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, what.rows.data()),
                        MakeBuffer(what.triangles.size() * 2, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, what.triangles.data())};
                });
        };
        const std::array<Buffer, 2> mesh = load(m);
        const VkBuffer copies = d.copies ? load(*d.copies)[0].buffer : VK_NULL_HANDLE;
        const std::uint32_t times = d.copies ? d.copies->Rows() : 1;
        const VkDescriptorPoolSize sizes[] = {{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 2},
                                              {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, MOST_PICTURES},
                                              {VK_DESCRIPTOR_TYPE_SAMPLER, 1},
                                              {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, MOST_BARE}};
        VkDescriptorPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        poolInfo.maxSets = 3;
        poolInfo.poolSizeCount = 4;
        poolInfo.pPoolSizes = sizes;
        VkDescriptorPool pool;
        Must(vkCreateDescriptorPool(device, &poolInfo, nullptr, &pool), "a set");
        Later([=] { vkDestroyDescriptorPool(device, pool, nullptr); });

        std::array<VkDescriptorSet, 3> given{};
        VkDescriptorSetAllocateInfo info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        info.descriptorPool = pool;
        info.descriptorSetCount = 3;
        const std::array<VkDescriptorSetLayout, 3> layoutsHere = SetsFor(d.oneSampler);
        info.pSetLayouts = layoutsHere.data();
        Must(vkAllocateDescriptorSets(device, &info, given.data()), "a set");
        const auto give = [&](std::uint32_t set, std::uint32_t binding, const VkDescriptorBufferInfo* buffer,
                              const VkDescriptorImageInfo* image,
                              VkDescriptorType kind = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER)
        {
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            write.dstSet = given[set];
            write.dstBinding = binding;
            write.descriptorCount = 1;
            write.descriptorType = buffer ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER : kind;
            write.pBufferInfo = buffer;
            write.pImageInfo = image;
            vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
        };
        const auto fill = [&](const std::vector<float>& with)
        { return MakeBuffer(with.size() * 4, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, with.data()); };
        const Buffer numbers =
            d.sharedRows ? Once(shared, d.sharedRows, [&] { return fill(*d.sharedRows); }) : fill(d.rows);
        const VkDescriptorBufferInfo from{numbers.buffer, 0, VK_WHOLE_SIZE};
        give(ROWS_SET, 0, &from, nullptr);
        if (d.points)
        {
            // At least room for what any "seen_" vertex half writes.
            const Buffer written =
                MakeBuffer(std::max(seen, std::size_t{m.Rows()} * times * 128), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
            const VkDescriptorBufferInfo to{written.buffer, 0, VK_WHOLE_SIZE};
            give(SEEN_SET, 0, &to, nullptr);
            if (out)
                *out = written;
        }
        if (d.pictures.size() > (d.oneSampler ? MOST_BARE : MOST_PICTURES))
            throw std::runtime_error("too many pictures");
        for (std::uint32_t i = 0; i < d.pictures.size(); ++i)
        {
            if (!d.pictures[i])
                continue;
            const VkDescriptorImageInfo image = Once(loaded, d.pictures[i], [&] { return Load(*d.pictures[i]); });
            if (!d.oneSampler)
                give(PICTURES_SET, i, nullptr, &image);
            else
            {
                give(PICTURES_SET, i + 1, nullptr, &image, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE);
                if (i == 0)
                    give(PICTURES_SET, 0, nullptr, &image, VK_DESCRIPTOR_TYPE_SAMPLER);
            }
        }

        const std::vector<std::uint8_t> push = d.numbers;
        const std::uint32_t count = static_cast<std::uint32_t>(m.triangles.size()), corners = m.Rows();
        const bool points = d.points;
        const VkPipelineLayout layout = layouts[d.oneSampler];
        return [=](VkCommandBuffer c, Bound& bound)
        {
            if (bound.pipeline != pipeline)
                vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
            if (bound.rows != numbers.buffer)
                vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, ROWS_SET, 1, &given[ROWS_SET], 0,
                                        nullptr);
            bound = {pipeline, numbers.buffer};
            vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, PICTURES_SET, points ? 2 : 1,
                                    &given[PICTURES_SET], 0, nullptr);
            vkCmdPushConstants(c, layout, BOTH, 0, static_cast<std::uint32_t>(push.size()), push.data());
            const VkDeviceSize zero = 0;
            vkCmdBindVertexBuffers(c, 0, 1, &mesh[0].buffer, &zero);
            if (copies)
                vkCmdBindVertexBuffers(c, 1, 1, &copies, &zero);
            if (points)
            {
                vkCmdDraw(c, corners, times, 0, 0);
                return;
            }
            vkCmdBindIndexBuffer(c, mesh[1].buffer, 0, VK_INDEX_TYPE_UINT16);
            vkCmdDrawIndexed(c, count, times, 0, 0, 0);
        };
    }

    std::string folder;
    VkInstance instance = VK_NULL_HANDLE;
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    VkPhysicalDeviceProperties properties{};
    VkPhysicalDeviceMemoryProperties memories{};
    VkDevice device = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    VkCommandPool commands = VK_NULL_HANDLE;
    VkRenderPass passes[2] = {}; // Without and with colour.
    VkDescriptorSetLayout sets[3] = {}, barePictures = VK_NULL_HANDLE;
    VkPipelineLayout layouts[2] = {}; // Pictures each with a sampler, and with one for all.
    bool writes = false, clock = false, anisotropy = false, blocks = false;
    std::vector<std::function<void()>> tidy;
    std::map<std::string, VkPipeline> pipelines;
    std::map<const Mesh*, std::array<Buffer, 2>> meshes;
    std::map<const Picture*, VkDescriptorImageInfo> loaded;
    std::map<const std::vector<float>*, Buffer> shared;
};
} // namespace

std::unique_ptr<Card> Card::Find(const std::string& folder, std::string& error)
{
    try
    {
        return std::make_unique<Real>(folder);
    }
    catch (const std::exception& e)
    {
        error = e.what();
        return nullptr;
    }
}
} // namespace card
