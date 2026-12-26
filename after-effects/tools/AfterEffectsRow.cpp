// Draws the steps that run in every picture as a program does: pass after pass, each in half floats, each with what the
// one before it made. The test card cannot do that. A pass has a price of its own, whatever is drawn in it, and most of
// that is waiting for the pass before it.
//     after_effects_row same
//         Whether the short rows give the same picture and the same average as the long ones, and hold it as told. A
//         test; without a card it passes, unless SEPTIM_CARD is set.
//     after_effects_row time WIDTH HEIGHT
//         The time of each row up to each of its passes, with many pictures at once, and that of the whole rows with
//         one picture in each 1/60 second.
#include "septim/after_effects/AfterEffects.h"

#include <vulkan/vulkan.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using namespace septim::after_effects;

namespace
{
constexpr VkFormat HALF_FLOATS = VK_FORMAT_R16G16B16A16_SFLOAT, FLOATS = VK_FORMAT_R32G32B32A32_SFLOAT;
constexpr VkImageLayout ANY = VK_IMAGE_LAYOUT_GENERAL; // One layout for all, to keep this short.
constexpr std::uint32_t MOST_READ = 3;

void Must(VkResult result, const char* what)
{
    if (result != VK_SUCCESS)
        throw std::runtime_error(std::string(what) + ": Vulkan says " + std::to_string(result));
}

struct Image
{
    VkImage image = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    std::uint32_t width = 0, height = 0;
    VkFormat format = HALF_FLOATS;
};

// One draw: a step, in the first `width` x `height` pixels of one picture of its pass.
struct Draw
{
    std::string pixel;
    std::vector<std::uint8_t> numbers;
    std::vector<const Image*> reads;
    std::uint32_t width = 0, height = 0;
    int into = -1; // Only this picture of the pass; -1 is all of them.
    VkPipeline pipeline = VK_NULL_HANDLE;
    VkDescriptorSet set = VK_NULL_HANDLE;
};

struct Pass
{
    std::string name;
    std::vector<const Image*> to;
    std::vector<Draw> draws;
    VkRenderPass pass = VK_NULL_HANDLE;
    VkFramebuffer frame = VK_NULL_HANDLE;
};

struct Row
{
    std::string name;
    std::vector<Pass> passes;
};

template <class T>
Draw Step(const char* pixel, const T& numbers, std::vector<const Image*> reads, std::uint32_t width,
          std::uint32_t height, int into = -1)
{
    Draw d;
    d.pixel = pixel;
    d.numbers.resize(sizeof(T));
    std::memcpy(d.numbers.data(), &numbers, sizeof(T));
    d.reads = std::move(reads);
    d.width = width;
    d.height = height;
    d.into = into;
    return d;
}

Pass Over(const char* name, std::vector<const Image*> to, std::vector<Draw> draws)
{
    Pass p;
    p.name = name;
    p.to = std::move(to);
    p.draws = std::move(draws);
    return p;
}

class Card
{
public:
    Card()
    {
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
    ~Card() { End(); }
    Card(const Card&) = delete;
    Card& operator=(const Card&) = delete;

    std::string Name() const { return properties.deviceName; }
    bool HasClock() const { return clock; }

    const Image* Make(std::uint32_t width, std::uint32_t height, VkFormat format = HALF_FLOATS)
    {
        images.push_back(std::make_unique<Image>());
        Image& i = *images.back();
        i.width = width;
        i.height = height;
        i.format = format;
        VkImageCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        info.imageType = VK_IMAGE_TYPE_2D;
        info.format = format;
        info.extent = {width, height, 1};
        info.mipLevels = info.arrayLayers = 1;
        info.samples = VK_SAMPLE_COUNT_1_BIT;
        info.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                     VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        Must(vkCreateImage(device, &info, nullptr, &i.image), "a picture");
        const VkImage image = i.image;
        Later([this, image] { vkDestroyImage(device, image, nullptr); });
        VkMemoryRequirements needs;
        vkGetImageMemoryRequirements(device, i.image, &needs);
        Must(vkBindImageMemory(device, i.image, Take(needs, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT), 0), "a picture");
        VkImageViewCreateInfo view{};
        view.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        view.image = i.image;
        view.viewType = VK_IMAGE_VIEW_TYPE_2D;
        view.format = format;
        view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        Must(vkCreateImageView(device, &view, nullptr, &i.view), "a picture");
        const VkImageView seen = i.view;
        Later([this, seen] { vkDestroyImageView(device, seen, nullptr); });
        // What was not drawn is far from what is right, so that a step that reads it shows.
        Run(
            [&](VkCommandBuffer c)
            {
                VkImageMemoryBarrier b{};
                b.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
                b.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
                b.newLayout = ANY;
                b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                b.image = i.image;
                b.subresourceRange = view.subresourceRange;
                vkCmdPipelineBarrier(c, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0,
                                     nullptr, 0, nullptr, 1, &b);
                const VkClearColorValue wrong{{99, 99, 99, 99}};
                vkCmdClearColorImage(c, i.image, ANY, &wrong, 1, &b.subresourceRange);
            });
        return &i;
    }

    // Four floats a pixel. The picture holds floats.
    void Fill(const Image& to, const std::vector<float>& four)
    {
        const Bytes from = MakeBytes(four.size() * 4);
        std::memcpy(from.memory, four.data(), four.size() * 4);
        const VkBufferImageCopy copy = Whole(to);
        Run([&](VkCommandBuffer c) { vkCmdCopyBufferToImage(c, from.buffer, to.image, ANY, 1, &copy); });
    }
    std::vector<float> Read(const Image& from)
    {
        const Bytes to = MakeBytes(std::size_t{from.width} * from.height * 16);
        const VkBufferImageCopy copy = Whole(from);
        Run([&](VkCommandBuffer c) { vkCmdCopyImageToBuffer(c, from.image, ANY, to.buffer, 1, &copy); });
        std::vector<float> four(std::size_t{from.width} * from.height * 4);
        std::memcpy(four.data(), to.memory, four.size() * 4);
        return four;
    }

    void Ready(Row& row)
    {
        for (Pass& p : row.passes)
        {
            MakePass(p);
            for (Draw& d : p.draws)
            {
                MakeSet(d);
                MakePipeline(p, d);
            }
        }
    }

    void DrawAll(const Row& row)
    {
        Run([&](VkCommandBuffer c) { Put(c, row, row.passes.size()); });
    }

    // Microseconds for one picture: `before`, and then the first passes of the row, `times` times.
    double Time(const Row& before, const Row& row, std::size_t passes, int times)
    {
        Run(
            [&](VkCommandBuffer c)
            {
                vkCmdResetQueryPool(c, stamps, 0, 2);
                vkCmdWriteTimestamp(c, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, stamps, 0);
                for (int i = 0; i < times; ++i)
                {
                    Put(c, before, before.passes.size());
                    Put(c, row, passes);
                }
                vkCmdWriteTimestamp(c, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, stamps, 1);
            });
        std::uint64_t at[2] = {};
        Must(vkGetQueryPoolResults(device, stamps, 0, 2, sizeof(at), at, 8,
                                   VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT),
             "the clock");
        return static_cast<double>(at[1] - at[0]) * static_cast<double>(properties.limits.timestampPeriod) / 1000 /
               times;
    }

private:
    struct Bytes
    {
        VkBuffer buffer = VK_NULL_HANDLE;
        void* memory = nullptr;
    };

    void Later(std::function<void()> f) { tidy.push_back(std::move(f)); }
    void End()
    {
        if (device)
            vkDeviceWaitIdle(device);
        for (; !tidy.empty(); tidy.pop_back())
            tidy.back()();
    }

    void Start()
    {
        VkApplicationInfo app{};
        app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        app.apiVersion = VK_API_VERSION_1_1;
        VkInstanceCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        info.pApplicationInfo = &app;
        std::vector<const char*> wanted;
        std::uint32_t count = 0;
        vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr);
        std::vector<VkExtensionProperties> known(count);
        vkEnumerateInstanceExtensionProperties(nullptr, &count, known.data());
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
        // It is never ended: a driver keeps some memory for itself until the program ends, and a leak checker would
        // take that for ours when the driver is unloaded before.
        static VkInstance instance = VK_NULL_HANDLE;
        Must(vkCreateInstance(&info, nullptr, &instance), "no Vulkan");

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
        if (!has.independentBlend)
            throw std::runtime_error("this card cannot draw into one picture of a pass alone");
        use.independentBlend = VK_TRUE;

        vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, nullptr);
        std::vector<VkQueueFamilyProperties> families(count);
        vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, families.data());
        std::uint32_t family = 0;
        while (family < count && !(families[family].queueFlags & VK_QUEUE_GRAPHICS_BIT))
            ++family;
        if (family == count)
            throw std::runtime_error("the card cannot draw");
        clock = families[family].timestampValidBits == 64;
        vkEnumerateDeviceExtensionProperties(physical, nullptr, &count, nullptr);
        known.resize(count);
        vkEnumerateDeviceExtensionProperties(physical, nullptr, &count, known.data());
        wanted.clear();
        for (const VkExtensionProperties& e : known)
            if (std::strcmp(e.extensionName, "VK_KHR_portability_subset") == 0)
                wanted.push_back("VK_KHR_portability_subset");
        const float first = 1;
        VkDeviceQueueCreateInfo queues{};
        queues.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        queues.queueFamilyIndex = family;
        queues.queueCount = 1;
        queues.pQueuePriorities = &first;
        VkDeviceCreateInfo made{};
        made.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
        made.queueCreateInfoCount = 1;
        made.pQueueCreateInfos = &queues;
        made.enabledExtensionCount = static_cast<std::uint32_t>(wanted.size());
        made.ppEnabledExtensionNames = wanted.data();
        made.pEnabledFeatures = &use;
        Must(vkCreateDevice(physical, &made, nullptr, &device), "the card");
        Later([this] { vkDestroyDevice(device, nullptr); });
        vkGetDeviceQueue(device, family, 0, &queue);

        VkCommandPoolCreateInfo pool{};
        pool.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        pool.queueFamilyIndex = family;
        Must(vkCreateCommandPool(device, &pool, nullptr, &commands), "commands");
        Later([this] { vkDestroyCommandPool(device, commands, nullptr); });
        VkQueryPoolCreateInfo query{};
        query.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
        query.queryType = VK_QUERY_TYPE_TIMESTAMP;
        query.queryCount = 2;
        Must(vkCreateQueryPool(device, &query, nullptr, &stamps), "the clock");
        Later([this] { vkDestroyQueryPool(device, stamps, nullptr); });

        VkSamplerCreateInfo smooth{};
        smooth.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        smooth.magFilter = smooth.minFilter = VK_FILTER_LINEAR;
        smooth.addressModeU = smooth.addressModeV = smooth.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        Must(vkCreateSampler(device, &smooth, nullptr, &sampler), "a sampler");
        Later([this] { vkDestroySampler(device, sampler, nullptr); });
        MakeLayouts();
    }

    void MakeLayouts()
    {
        VkDescriptorSetLayoutBinding bindings[MOST_READ] = {};
        for (std::uint32_t i = 0; i < MOST_READ; ++i)
        {
            bindings[i].binding = i;
            bindings[i].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            bindings[i].descriptorCount = 1;
            bindings[i].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
        }
        VkDescriptorSetLayoutCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        Must(vkCreateDescriptorSetLayout(device, &info, nullptr, &sets[0]), "a layout");
        Later([this] { vkDestroyDescriptorSetLayout(device, sets[0], nullptr); });
        info.bindingCount = MOST_READ;
        info.pBindings = bindings;
        Must(vkCreateDescriptorSetLayout(device, &info, nullptr, &sets[PICTURES_SET]), "a layout");
        Later([this] { vkDestroyDescriptorSetLayout(device, sets[PICTURES_SET], nullptr); });
        const VkPushConstantRange push{VK_SHADER_STAGE_FRAGMENT_BIT, 0, 128};
        VkPipelineLayoutCreateInfo made{};
        made.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        made.setLayoutCount = 2;
        made.pSetLayouts = sets;
        made.pushConstantRangeCount = 1;
        made.pPushConstantRanges = &push;
        Must(vkCreatePipelineLayout(device, &made, nullptr, &layout), "a layout");
        Later([this] { vkDestroyPipelineLayout(device, layout, nullptr); });
    }

    VkDeviceMemory Take(const VkMemoryRequirements& needs, VkMemoryPropertyFlags flags)
    {
        for (std::uint32_t i = 0; i < memories.memoryTypeCount; ++i)
            if ((needs.memoryTypeBits >> i & 1) && (memories.memoryTypes[i].propertyFlags & flags) == flags)
            {
                VkMemoryAllocateInfo info{};
                info.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
                info.allocationSize = needs.size;
                info.memoryTypeIndex = i;
                VkDeviceMemory memory;
                Must(vkAllocateMemory(device, &info, nullptr, &memory), "memory");
                Later([this, memory] { vkFreeMemory(device, memory, nullptr); });
                return memory;
            }
        throw std::runtime_error("no such memory on this card");
    }

    Bytes MakeBytes(std::size_t size)
    {
        VkBufferCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        info.size = size;
        info.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        Bytes b;
        Must(vkCreateBuffer(device, &info, nullptr, &b.buffer), "a buffer");
        const VkBuffer made = b.buffer;
        Later([this, made] { vkDestroyBuffer(device, made, nullptr); });
        VkMemoryRequirements needs;
        vkGetBufferMemoryRequirements(device, b.buffer, &needs);
        const VkDeviceMemory memory =
            Take(needs, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        Must(vkBindBufferMemory(device, b.buffer, memory, 0), "a buffer");
        Must(vkMapMemory(device, memory, 0, VK_WHOLE_SIZE, 0, &b.memory), "a buffer");
        return b;
    }

    static VkBufferImageCopy Whole(const Image& i)
    {
        VkBufferImageCopy copy{};
        copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        copy.imageExtent = {i.width, i.height, 1};
        return copy;
    }

    template <class F> void Run(F f)
    {
        VkCommandBufferAllocateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        info.commandPool = commands;
        info.commandBufferCount = 1;
        VkCommandBuffer c;
        Must(vkAllocateCommandBuffers(device, &info, &c), "commands");
        VkCommandBufferBeginInfo begin{};
        begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        Must(vkBeginCommandBuffer(c, &begin), "commands");
        f(c);
        Wait(c, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
             VK_PIPELINE_STAGE_HOST_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
             VK_ACCESS_HOST_READ_BIT | VK_ACCESS_SHADER_READ_BIT);
        Must(vkEndCommandBuffer(c), "commands");
        VkSubmitInfo submit{};
        submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &c;
        Must(vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE), "drawing");
        Must(vkQueueWaitIdle(queue), "drawing");
        vkFreeCommandBuffers(device, commands, 1, &c);
    }

    static void Wait(VkCommandBuffer c, VkPipelineStageFlags before, VkAccessFlags written, VkPipelineStageFlags after,
                     VkAccessFlags used)
    {
        VkMemoryBarrier b{};
        b.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        b.srcAccessMask = written;
        b.dstAccessMask = used;
        vkCmdPipelineBarrier(c, before, after, 0, 1, &b, 0, nullptr, 0, nullptr);
    }

    void MakePass(Pass& p)
    {
        std::vector<VkAttachmentDescription> pictures;
        std::vector<VkAttachmentReference> named;
        std::vector<VkImageView> views;
        for (const Image* i : p.to)
        {
            VkAttachmentDescription a{};
            a.format = i->format;
            a.samples = VK_SAMPLE_COUNT_1_BIT;
            a.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; // Every pixel that is used later is drawn.
            a.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            a.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            a.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            a.initialLayout = a.finalLayout = ANY;
            named.push_back({static_cast<std::uint32_t>(pictures.size()), ANY});
            pictures.push_back(a);
            views.push_back(i->view);
        }
        VkSubpassDescription sub{};
        sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        sub.colorAttachmentCount = static_cast<std::uint32_t>(named.size());
        sub.pColorAttachments = named.data();
        VkRenderPassCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
        info.attachmentCount = static_cast<std::uint32_t>(pictures.size());
        info.pAttachments = pictures.data();
        info.subpassCount = 1;
        info.pSubpasses = &sub;
        Must(vkCreateRenderPass(device, &info, nullptr, &p.pass), "a pass");
        const VkRenderPass pass = p.pass;
        Later([this, pass] { vkDestroyRenderPass(device, pass, nullptr); });
        VkFramebufferCreateInfo frame{};
        frame.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        frame.renderPass = p.pass;
        frame.attachmentCount = static_cast<std::uint32_t>(views.size());
        frame.pAttachments = views.data();
        frame.width = p.to[0]->width;
        frame.height = p.to[0]->height;
        frame.layers = 1;
        Must(vkCreateFramebuffer(device, &frame, nullptr, &p.frame), "a place to draw");
        const VkFramebuffer made = p.frame;
        Later([this, made] { vkDestroyFramebuffer(device, made, nullptr); });
    }

    void MakeSet(Draw& d)
    {
        const VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, MOST_READ};
        VkDescriptorPoolCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        info.maxSets = 1;
        info.poolSizeCount = 1;
        info.pPoolSizes = &size;
        VkDescriptorPool pool;
        Must(vkCreateDescriptorPool(device, &info, nullptr, &pool), "a set");
        Later([this, pool] { vkDestroyDescriptorPool(device, pool, nullptr); });
        VkDescriptorSetAllocateInfo one{};
        one.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        one.descriptorPool = pool;
        one.descriptorSetCount = 1;
        one.pSetLayouts = &sets[PICTURES_SET];
        Must(vkAllocateDescriptorSets(device, &one, &d.set), "a set");
        for (std::uint32_t i = 0; i < d.reads.size(); ++i)
        {
            const VkDescriptorImageInfo image{sampler, d.reads[i]->view, ANY};
            VkWriteDescriptorSet write{};
            write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            write.dstSet = d.set;
            write.dstBinding = i;
            write.descriptorCount = 1;
            write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            write.pImageInfo = &image;
            vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
        }
    }

    VkShaderModule Shader(const std::string& name)
    {
        std::ifstream file(std::string(SHADERS_COMPILED) + "/" + name + ".spv", std::ios::binary);
        const std::vector<char> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        if (bytes.empty())
            throw std::runtime_error("no shader " + name);
        std::vector<std::uint32_t> words(bytes.size() / 4);
        std::memcpy(words.data(), bytes.data(), words.size() * 4);
        VkShaderModuleCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        info.codeSize = words.size() * 4;
        info.pCode = words.data();
        VkShaderModule made;
        Must(vkCreateShaderModule(device, &info, nullptr, &made), name.c_str());
        Later([this, made] { vkDestroyShaderModule(device, made, nullptr); });
        return made;
    }

    void MakePipeline(const Pass& p, Draw& d)
    {
        VkPipelineShaderStageCreateInfo stages[2] = {};
        const std::string names[2] = {"whole.vert", d.pixel};
        for (int i = 0; i < 2; ++i)
        {
            stages[i].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            stages[i].stage = i == 0 ? VK_SHADER_STAGE_VERTEX_BIT : VK_SHADER_STAGE_FRAGMENT_BIT;
            stages[i].module = Shader(names[i]);
            stages[i].pName = "main";
        }
        VkPipelineVertexInputStateCreateInfo input{};
        input.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
        VkPipelineInputAssemblyStateCreateInfo assembly{};
        assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        const VkViewport port{0, 0, static_cast<float>(d.width), static_cast<float>(d.height), 0, 1};
        const VkRect2D scissor{{0, 0}, {d.width, d.height}};
        VkPipelineViewportStateCreateInfo viewport{};
        viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        viewport.viewportCount = viewport.scissorCount = 1;
        viewport.pViewports = &port;
        viewport.pScissors = &scissor;
        VkPipelineRasterizationStateCreateInfo raster{};
        raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        raster.lineWidth = 1;
        VkPipelineMultisampleStateCreateInfo samples{};
        samples.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        std::vector<VkPipelineColorBlendAttachmentState> writes(p.to.size());
        for (std::size_t i = 0; i < writes.size(); ++i)
            if (d.into < 0 || d.into == static_cast<int>(i))
                writes[i].colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                           VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        VkPipelineColorBlendStateCreateInfo blend{};
        blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        blend.attachmentCount = static_cast<std::uint32_t>(writes.size());
        blend.pAttachments = writes.data();
        VkGraphicsPipelineCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        info.stageCount = 2;
        info.pStages = stages;
        info.pVertexInputState = &input;
        info.pInputAssemblyState = &assembly;
        info.pViewportState = &viewport;
        info.pRasterizationState = &raster;
        info.pMultisampleState = &samples;
        info.pColorBlendState = &blend;
        info.layout = layout;
        info.renderPass = p.pass;
        Must(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &info, nullptr, &d.pipeline), "a pipeline");
        const VkPipeline made = d.pipeline;
        Later([this, made] { vkDestroyPipeline(device, made, nullptr); });
    }

    void Put(VkCommandBuffer c, const Row& row, std::size_t passes) const
    {
        for (std::size_t i = 0; i < passes; ++i)
        {
            const Pass& p = row.passes[i];
            VkRenderPassBeginInfo begin{};
            begin.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
            begin.renderPass = p.pass;
            begin.framebuffer = p.frame;
            begin.renderArea.extent = {p.to[0]->width, p.to[0]->height};
            vkCmdBeginRenderPass(c, &begin, VK_SUBPASS_CONTENTS_INLINE);
            for (const Draw& d : p.draws)
            {
                vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, d.pipeline);
                vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, PICTURES_SET, 1, &d.set, 0,
                                        nullptr);
                vkCmdPushConstants(c, layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                                   static_cast<std::uint32_t>(d.numbers.size()), d.numbers.data());
                vkCmdDraw(c, 3, 1, 0, 0);
            }
            vkCmdEndRenderPass(c);
            // Only the pixel half waits: what the vertex half does needs no picture.
            Wait(c, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                 VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                     VK_PIPELINE_STAGE_TRANSFER_BIT,
                 VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_TRANSFER_READ_BIT);
        }
    }

    VkPhysicalDevice physical = VK_NULL_HANDLE;
    VkPhysicalDeviceProperties properties{};
    VkPhysicalDeviceMemoryProperties memories{};
    VkDevice device = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    VkCommandPool commands = VK_NULL_HANDLE;
    VkQueryPool stamps = VK_NULL_HANDLE;
    VkSampler sampler = VK_NULL_HANDLE;
    VkDescriptorSetLayout sets[2] = {};
    VkPipelineLayout layout = VK_NULL_HANDLE;
    bool clock = false;
    std::vector<std::unique_ptr<Image>> images;
    std::vector<std::function<void()>> tidy;
};

// What the rows draw into, each its own, and the rows themselves.
struct Rows
{
    const Image *world, *was; // What the game drew, and the average of last time.
    struct Out
    {
        const Image *picture, *average;
    };
    Row before; // Makes the world anew, out of the last picture, so that the rows of two pictures wait for each other.
    std::vector<Row> rows; // Two and two: the long one, and the short one that must do the same.
    std::vector<Out> outs;
};

Rows MakeRows(Card& card, std::uint32_t width, std::uint32_t height, VkFormat format, float longest = 1)
{
    const auto small = [&] { return card.Make(SMALL, SMALL, format); };
    const auto dot = [&] { return card.Make(1, 1, format); };
    Rows r;
    r.world = card.Make(width, height, format);
    r.was = dot();
    const Image* const out = card.Make(width, height, format);
    const Eye& eye = INSIDE;
    const Where all(width, height), little(SMALL, SMALL), sixteen(SMALLEST, SMALLEST);
    AverageNumbers one;
    one.left = AverageLeft(eye, 1.0f / 60);
    one.longest = longest;
    AverageNumbers many = one;
    many.size = SMALLEST;
    const BrightnessNumbers brightness{all, eye.upTo};
    BrightPartNumbers part;
    part.where = little;
    SetBrightPart(part, eye);
    Blur blur;
    SetGlow(blur, eye);
    blur.where = little;
    const Blur across = blur.Across(), down = blur.Down();

    r.before = {"", {Over("world", {r.world}, {Step("night_sight.frag", all, {out}, width, height)})}};

    const Image *a = small(), *b = card.Make(SMALLEST, SMALLEST, format), *c = dot(), *d = dot(), *e = small(),
                *f = small(), *g = small();
    const Pass to256 = Over("to 256", {a}, {Step("smaller.frag", little, {r.world}, SMALL, SMALL)});
    const Pass to16 = Over("to 16", {b}, {Step("smaller.frag", sixteen, {a}, SMALLEST, SMALLEST)});
    const Pass to1 = Over("to 1", {c}, {Step("smaller.frag", Where(1, 1), {b}, 1, 1)});
    const Pass average = Over("average", {d}, {Step("average.frag", one, {c, r.was}, 1, 1)});
    const Pass averageOf16 = Over("average of 16", {d}, {Step("average.frag", many, {b, r.was}, 1, 1)});
    const Pass end = Over("brightness", {out}, {Step("brightness.frag", brightness, {r.world, d}, width, height)});
    r.rows.push_back({"without the glow of the game, long", {to256, to16, to1, average, end}});
    r.rows.push_back({"without the glow of the game, short", {to256, to16, averageOf16, end}});
    r.outs = {{out, d}, {out, d}};

    r.rows.push_back(
        {"with the glow of the game, long",
         {to256, to16, to1, average, Over("bright part", {e}, {Step("bright_part.frag", part, {a}, SMALL, SMALL)}),
          Over("across", {f}, {Step("blur.frag", across, {e}, SMALL, SMALL)}),
          Over("down", {g}, {Step("blur.frag", down, {f}, SMALL, SMALL)}),
          Over("brightness", {out}, {Step("brightness_glow.frag", brightness, {r.world, d, g}, width, height)})}});
    r.outs.push_back({out, d});

    // Pictures of its own, so that a step that was forgotten shows.
    const Image *small2 = small(), *bright2 = small(), *across2 = small(), *glow2 = small(), *corner = small(),
                *kept = small();
    r.rows.push_back(
        {"with the glow of the game, short",
         {Over("to 256, bright part", {small2, bright2}, {Step("smaller_bright.frag", part, {r.world}, SMALL, SMALL)}),
          Over("across, to 16", {across2, corner},
               {Step("blur.frag", across, {bright2}, SMALL, SMALL, 0),
                Step("smaller_along.frag", sixteen, {small2}, SMALLEST, SMALLEST, 1)}),
          Over("down, average", {glow2, kept},
               {Step("blur.frag", down, {across2}, SMALL, SMALL, 0),
                Step("average_along.frag", many, {corner, r.was}, 1, 1, 1)}),
          Over("brightness", {out},
               {Step("brightness_glow.frag", brightness, {r.world, kept, glow2}, width, height)})}});
    r.outs.push_back({out, kept});
    card.Ready(r.before);
    for (Row& row : r.rows)
        card.Ready(row);
    return r;
}

// A made-up picture with small bright things in the dark, some of them far above 1.
std::vector<float> World(std::uint32_t width, std::uint32_t height)
{
    std::vector<float> four;
    four.reserve(std::size_t{width} * height * 4);
    std::uint32_t chance = 1;
    for (std::uint32_t y = 0; y < height; ++y)
        for (std::uint32_t x = 0; x < width; ++x)
        {
            chance = chance * 1664525u + 1013904223u;
            const float light = 0.2f + 0.5f * static_cast<float>(x) / static_cast<float>(width);
            const float more = (chance >> 24) == 0 ? 30.0f : 0.0f;
            four.insert(four.end(), {light + more, light * static_cast<float>(y) / static_cast<float>(height) + more,
                                     0.3f * light, 1});
        }
    return four;
}

int Same(Card& card)
{
    bool good = true;
    // A size that is a whole number of times the small one, one that is not, and one that is smaller.
    const std::uint32_t sizes[][2] = {{1024, 512}, {643, 361}, {200, 120}};
    // Once with an average that may stay as it is, and with one that is too long for each of these numbers.
    const struct
    {
        float longest, was, held; // How long the average is at last, or 0 when nothing holds it.
    } tries[] = {{1, 0.6f, 0}, {1, 9, 1}, {0, 9, 1}, {1.1f, 9, 1.1f}, {1.3f, 9, 1.3f}, {2, 9, 2}};
    for (const auto& size : sizes)
        for (const auto& t : tries)
        {
            const Rows r = MakeRows(card, size[0], size[1], FLOATS, t.longest);
            card.Fill(*r.world, World(size[0], size[1]));
            card.Fill(*r.was, {0.8f * t.was, t.was, 1.2f * t.was, 1});
            std::vector<float> pictures[2], averages[2];
            for (std::size_t i = 0; i < r.rows.size(); ++i)
            {
                card.Fill(*r.outs[i].picture, std::vector<float>(std::size_t{size[0]} * size[1] * 4, 99.0f));
                card.DrawAll(r.rows[i]);
                pictures[i % 2] = card.Read(*r.outs[i].picture);
                averages[i % 2] = card.Read(*r.outs[i].average);
                averages[i % 2].resize(3); // Of the short row only the first pixel was drawn.
                if (i % 2 == 0)
                    continue;
                float off = 0;
                bool numbers = true;
                for (const auto* two : {pictures, averages})
                    for (std::size_t k = 0; k < two[0].size(); ++k)
                    {
                        off = std::max(off, std::abs(two[0][k] - two[1][k]));
                        numbers = numbers && std::isfinite(two[0][k]) && std::isfinite(two[1][k]);
                    }
                const std::vector<float>& a = averages[1];
                const float far = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
                const bool same = numbers && off < 0.0005f && (t.held == 0 || std::abs(far - t.held) < 0.0005f);
                std::printf("%s %-36s %4u x %-4u at most %.1e off, the average %.4f long, and it may be %.1f\n",
                            same ? "good " : "WRONG", r.rows[i].name.c_str(), size[0], size[1],
                            static_cast<double>(off), static_cast<double>(far), static_cast<double>(t.longest));
                good = good && same;
            }
        }
    return good ? 0 : 1;
}

int Times(Card& card, std::uint32_t width, std::uint32_t height)
{
    if (!card.HasClock())
        throw std::runtime_error("this card has no clock");
    const Rows r = MakeRows(card, width, height, HALF_FLOATS);
    std::printf("%s, %u x %u, microseconds up to and with each pass\n", card.Name().c_str(), width, height);
    for (const bool paced : {false, true})
    {
        std::printf(paced ? "\nOne picture in each 1/60 second:\n" : "\nTwenty pictures at once:\n");
        // All of them in turn and that many times, so that what else the card does falls on each alike.
        std::vector<std::vector<double>> spent;
        auto next = std::chrono::steady_clock::now();
        const int rounds = 40;
        for (int round = 0; round < rounds; ++round)
        {
            std::size_t at = 0;
            const auto one = [&](const Row& row, std::size_t passes)
            {
                if (spent.size() <= at)
                    spent.emplace_back();
                if (!paced)
                    spent[at].push_back(card.Time(r.before, row, passes, 20));
                // A program draws the same row in every picture, so the first one of a row does not count.
                for (int picture = 0; paced && picture < 4; ++picture)
                {
                    next = std::max(next, std::chrono::steady_clock::now()) + std::chrono::microseconds(16667);
                    std::this_thread::sleep_until(next);
                    const double now = card.Time(r.before, row, passes, 1);
                    if (picture > 0)
                        spent[at].push_back(now);
                }
                ++at;
            };
            one(r.before, 0);
            for (const Row& row : r.rows)
                for (std::size_t k = paced ? row.passes.size() : 1; k <= row.passes.size(); ++k)
                    one(row, k);
        }
        // Other programs use the card too, and can only make it slower: so a quick one of them all counts.
        std::vector<double> quick;
        for (std::vector<double>& s : spent)
        {
            std::sort(s.begin(), s.end());
            quick.push_back(s[s.size() / 4]);
        }
        std::size_t at = 1;
        for (const Row& row : r.rows)
        {
            if (paced)
            {
                std::printf("  %-36s %8.0f\n", row.name.c_str(), quick[at++] - quick[0]);
                continue;
            }
            std::printf("  %s\n", row.name.c_str());
            for (const Pass& p : row.passes)
                std::printf("    %-24s %8.0f\n", p.name.c_str(), quick[at++] - quick[0]);
        }
    }
    return 0;
}
} // namespace

int main(int count, char** words)
{
    const std::string what = count > 1 ? words[1] : "";
    const int width = count == 4 ? std::atoi(words[2]) : 0, height = count == 4 ? std::atoi(words[3]) : 0;
    const bool time = what == "time" && width > 0 && height > 0 && width <= 16384 && height <= 16384;
    if (!time && !(what == "same" && count == 2))
    {
        std::fprintf(stderr, "after_effects_row same, or time WIDTH HEIGHT\n");
        return 1;
    }
    std::unique_ptr<Card> card;
    try
    {
        card = std::make_unique<Card>();
    }
    catch (const std::exception& e)
    {
        const char* must = std::getenv("SEPTIM_CARD");
        std::printf("not drawn: %s\n", e.what());
        return time || (must && *must) ? 1 : 0;
    }
    try
    {
        return time ? Times(*card, static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height)) : Same(*card);
    }
    catch (const std::exception& e)
    {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
}
