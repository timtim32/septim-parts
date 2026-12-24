#include "Card.h"

#include <vulkan/vulkan.h>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <stdexcept>

using namespace septim::shadows;

namespace card
{
namespace
{
constexpr VkFormat DEPTH = VK_FORMAT_D32_SFLOAT;
constexpr std::uint32_t CORNERS_SET = 2;

void Must(VkResult result, const char* what)
{
    if (result != VK_SUCCESS)
        throw std::runtime_error(std::string(what) + ": Vulkan says " + std::to_string(result));
}

bool HasHoles(Shape s) { return s == Shape::Holes || s == Shape::BodyHoles; }
bool HasBones(Shape s) { return s == Shape::Body || s == Shape::BodyHoles; }

using Step = std::function<void(VkCommandBuffer)>;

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

class Real final : public Card
{
public:
    Real()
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

    bool Depth(std::uint32_t width, std::uint32_t height, const Rectangle& to, const std::vector<Draw>& draws,
               std::vector<float>& depth, std::string& error) override
    {
        return Try(error,
                   [&]
                   {
                       const Image map =
                           MakeImage(DEPTH, width, height, 1, {},
                                     VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
                       const Buffer back =
                           MakeBuffer(std::size_t{width} * height * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT);
                       std::vector<Step> steps;
                       for (const Draw& d : draws)
                           steps.push_back(Prepare(d, nullptr));
                       DrawInto(map, width, height, to, steps,
                                [&](VkCommandBuffer c)
                                {
                                    VkBufferImageCopy copy{};
                                    copy.imageSubresource = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 0, 1};
                                    copy.imageExtent = {width, height, 1};
                                    vkCmdCopyImageToBuffer(c, map.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                                           back.buffer, 1, &copy);
                                });
                       const float* values = static_cast<const float*>(back.memory);
                       depth.assign(values, values + std::size_t{width} * height);
                   });
    }

    bool Corners(const Draw& draw, std::vector<std::array<float, 4>>& corners, std::string& error) override
    {
        return Try(error,
                   [&]
                   {
                       if (!cornersToo)
                           throw std::runtime_error("this card cannot write from a vertex shader");
                       const std::uint32_t rows = draw.mesh->Rows();
                       const Buffer out = MakeBuffer(std::size_t{rows} * 16, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
                       const Image map =
                           MakeImage(DEPTH, 4, 4, 1, {},
                                     VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
                       DrawInto(map, 4, 4, {0, 0, 4, 4}, {Prepare(draw, &out)}, [](VkCommandBuffer) {});
                       corners.resize(rows);
                       std::memcpy(corners.data(), out.memory, std::size_t{rows} * 16);
                   });
    }

private:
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
        use.vertexPipelineStoresAndAtomics = cornersToo = has.vertexPipelineStoresAndAtomics;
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

        MakePass();
        MakeLayouts();
    }

    void MakePass()
    {
        VkAttachmentDescription depth{};
        depth.format = DEPTH;
        depth.samples = VK_SAMPLE_COUNT_1_BIT;
        depth.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        depth.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        depth.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        depth.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        depth.finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        const VkAttachmentReference reference{0, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
        VkSubpassDescription sub{};
        sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        sub.pDepthStencilAttachment = &reference;
        VkSubpassDependency after{};
        after.dstSubpass = VK_SUBPASS_EXTERNAL;
        after.srcStageMask = VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        after.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        after.dstStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT;
        after.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        VkRenderPassCreateInfo info{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
        info.attachmentCount = 1;
        info.pAttachments = &depth;
        info.subpassCount = 1;
        info.pSubpasses = &sub;
        info.dependencyCount = 1;
        info.pDependencies = &after;
        Must(vkCreateRenderPass(device, &info, nullptr, &pass), "a pass");
    }

    void MakeLayouts()
    {
        const VkDescriptorType types[3] = {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                                           VK_DESCRIPTOR_TYPE_STORAGE_BUFFER};
        for (std::uint32_t i = 0; i < 3; ++i)
        {
            VkDescriptorSetLayoutBinding binding{};
            binding.descriptorType = types[i];
            binding.descriptorCount = 1;
            binding.stageFlags = i == PICTURE_SET ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_VERTEX_BIT;
            VkDescriptorSetLayoutCreateInfo info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
            info.bindingCount = 1;
            info.pBindings = &binding;
            Must(vkCreateDescriptorSetLayout(device, &info, nullptr, &sets[i]), "a layout");
        }
        const VkPushConstantRange push{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Numbers)};
        VkPipelineLayoutCreateInfo info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        info.setLayoutCount = 3;
        info.pSetLayouts = sets;
        info.pushConstantRangeCount = 1;
        info.pPushConstantRanges = &push;
        Must(vkCreatePipelineLayout(device, &info, nullptr, &layout), "a layout");
    }

    void End()
    {
        Tidy();
        if (device)
        {
            vkDestroyPipelineLayout(device, layout, nullptr);
            for (VkDescriptorSetLayout s : sets)
                vkDestroyDescriptorSetLayout(device, s, nullptr);
            vkDestroyRenderPass(device, pass, nullptr);
            vkDestroyCommandPool(device, commands, nullptr);
            vkDestroyDevice(device, nullptr);
        }
        if (instance)
            vkDestroyInstance(instance, nullptr);
    }

    // What one Depth or Corners made goes away at its end, the last first.
    void Later(std::function<void()> f) { tidy.push_back(std::move(f)); }
    void Tidy()
    {
        while (!tidy.empty())
        {
            tidy.back()();
            tidy.pop_back();
        }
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
                    VkComponentMapping read, VkImageUsageFlags usage)
    {
        VkImageCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        info.imageType = VK_IMAGE_TYPE_2D;
        info.format = format;
        info.extent = {width, height, 1};
        info.mipLevels = levels;
        info.arrayLayers = 1;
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
        view.viewType = VK_IMAGE_VIEW_TYPE_2D;
        view.format = format;
        view.components = read;
        view.subresourceRange = {format == DEPTH ? VkImageAspectFlags{VK_IMAGE_ASPECT_DEPTH_BIT}
                                                 : VkImageAspectFlags{VK_IMAGE_ASPECT_COLOR_BIT},
                                 0, levels, 0, 1};
        Must(vkCreateImageView(device, &view, nullptr, &i.view), "a picture");
        const VkImageView seen = i.view;
        Later([=] { vkDestroyImageView(device, seen, nullptr); });
        return i;
    }

    template <class F>
    void DrawInto(const Image& map, std::uint32_t width, std::uint32_t height, const Rectangle& to,
                  const std::vector<Step>& steps, F after)
    {
        VkFramebufferCreateInfo frame{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        frame.renderPass = pass;
        frame.attachmentCount = 1;
        frame.pAttachments = &map.view;
        frame.width = width;
        frame.height = height;
        frame.layers = 1;
        VkFramebuffer framebuffer;
        Must(vkCreateFramebuffer(device, &frame, nullptr, &framebuffer), "a place to draw");
        Later([=] { vkDestroyFramebuffer(device, framebuffer, nullptr); });
        Run(
            [&](VkCommandBuffer c)
            {
                VkClearValue empty{};
                empty.depthStencil.depth = 1;
                VkRenderPassBeginInfo begin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
                begin.renderPass = pass;
                begin.framebuffer = framebuffer;
                begin.renderArea.extent = {width, height};
                begin.clearValueCount = 1;
                begin.pClearValues = &empty;
                vkCmdBeginRenderPass(c, &begin, VK_SUBPASS_CONTENTS_INLINE);
                const Viewport v = ViewportFor(to.x, to.y, to.width, to.height);
                const VkViewport viewport{v.x, v.y, v.width, v.height, v.nearest, v.farthest};
                const VkRect2D scissor{{to.x, to.y}, {to.width, to.height}};
                vkCmdSetViewport(c, 0, 1, &viewport);
                vkCmdSetScissor(c, 0, 1, &scissor);
                for (const Step& step : steps)
                    step(c);
                vkCmdEndRenderPass(c);
                after(c);
            });
    }

    template <class F> void Run(F f)
    {
        VkCommandBufferAllocateInfo info{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        info.commandPool = commands;
        info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        info.commandBufferCount = 1;
        VkCommandBuffer c;
        Must(vkAllocateCommandBuffers(device, &info, &c), "commands");
        Later([=] { vkFreeCommandBuffers(device, commands, 1, &c); });
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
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
        Must(vkQueueWaitIdle(queue), "drawing");
    }

    VkShaderModule Shader(const std::string& name)
    {
        std::ifstream file(std::string(SHADOWS_COMPILED) + "/" + name + ".spv", std::ios::binary);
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

    VkPipeline Pipeline(const Draw& d, bool corners)
    {
        static const char* const names[] = {"solid.vert", "holes.vert", "body.vert", "body_holes.vert"};
        const std::string vertex = names[static_cast<int>(d.shape)];
        VkPipelineShaderStageCreateInfo stages[2] = {{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO},
                                                     {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}};
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
        stages[0].module = Shader(corners ? "corners_" + vertex : vertex);
        stages[0].pName = "main";
        const VkSpecializationMapEntry entry{HOLES_TEST, 0, sizeof(d.test)};
        const VkSpecializationInfo constants{1, &entry, sizeof(d.test), &d.test};
        const bool holes = HasHoles(d.shape) && !corners;
        if (holes)
        {
            stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
            stages[1].module = Shader("holes.frag");
            stages[1].pName = "main";
            stages[1].pSpecializationInfo = &constants;
        }

        const VkVertexInputBindingDescription row{0, d.mesh->rowBytes, VK_VERTEX_INPUT_RATE_VERTEX};
        std::vector<VkVertexInputAttributeDescription> values{
            {PLACE, 0, VK_FORMAT_R32G32B32_SFLOAT, d.mesh->at[PLACE]}};
        if (HasHoles(d.shape))
            values.push_back({PICTURE_PLACE, 0, VK_FORMAT_R32G32_SFLOAT, d.mesh->at[PICTURE_PLACE]});
        if (HasBones(d.shape))
        {
            values.push_back({WEIGHTS, 0, VK_FORMAT_R32G32B32_SFLOAT, d.mesh->at[WEIGHTS]});
            values.push_back({BONE_NUMBERS, 0, VK_FORMAT_R8G8B8A8_UINT, d.mesh->at[BONE_NUMBERS]});
        }
        VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        input.vertexBindingDescriptionCount = 1;
        input.pVertexBindingDescriptions = &row;
        input.vertexAttributeDescriptionCount = static_cast<std::uint32_t>(values.size());
        input.pVertexAttributeDescriptions = values.data();
        VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        assembly.topology = corners         ? VK_PRIMITIVE_TOPOLOGY_POINT_LIST
                            : d.mesh->strip ? VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP
                                            : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        viewport.viewportCount = viewport.scissorCount = 1;
        VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        raster.polygonMode = VK_POLYGON_MODE_FILL;
        raster.cullMode = VK_CULL_MODE_NONE;
        raster.lineWidth = 1;
        VkPipelineMultisampleStateCreateInfo samples{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        VkPipelineDepthStencilStateCreateInfo depth{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
        depth.depthTestEnable = depth.depthWriteEnable = VK_TRUE;
        depth.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
        const VkDynamicState changing[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dynamic.dynamicStateCount = 2;
        dynamic.pDynamicStates = changing;

        VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        info.stageCount = holes ? 2 : 1;
        info.pStages = stages;
        info.pVertexInputState = &input;
        info.pInputAssemblyState = &assembly;
        info.pViewportState = &viewport;
        info.pRasterizationState = &raster;
        info.pMultisampleState = &samples;
        info.pDepthStencilState = &depth;
        info.pDynamicState = &dynamic;
        info.layout = layout;
        info.renderPass = pass;
        VkPipeline pipeline;
        Must(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline), "a pipeline");
        Later([=] { vkDestroyPipeline(device, pipeline, nullptr); });
        return pipeline;
    }

    VkDescriptorImageInfo Load(const Picture& p)
    {
        const std::size_t bytesOfOne = p.kind == Kind::Alpha8 ? 1 : p.kind == Kind::AlphaHalf ? 2 : 0;
        if (bytesOfOne == 0 && !blocks)
            throw std::runtime_error("this card cannot read DXT");
        static const VkFormat formats[] = {VK_FORMAT_R8_UNORM, VK_FORMAT_BC1_RGBA_UNORM_BLOCK,
                                           VK_FORMAT_BC2_UNORM_BLOCK, VK_FORMAT_BC3_UNORM_BLOCK, VK_FORMAT_R16_SFLOAT};
        VkComponentMapping read{};
        if (bytesOfOne > 0)
            read.a = VK_COMPONENT_SWIZZLE_R;
        const Image image = MakeImage(formats[static_cast<int>(p.kind)], p.width, p.height, p.levels, read,
                                      VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
        const Buffer bytes = MakeBuffer(p.bytes.size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, p.bytes.data());
        std::vector<VkBufferImageCopy> copies;
        std::size_t at = 0;
        for (std::uint32_t level = 0; level < p.levels; ++level)
        {
            VkBufferImageCopy copy{};
            copy.bufferOffset = at;
            copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, level, 0, 1};
            copy.imageExtent = {std::max(1u, p.width >> level), std::max(1u, p.height >> level), 1};
            copies.push_back(copy);
            const std::size_t w = copy.imageExtent.width, h = copy.imageExtent.height;
            at += bytesOfOne > 0 ? w * h * bytesOfOne : (w + 3) / 4 * ((h + 3) / 4) * (p.kind == Kind::Dxt1 ? 8 : 16);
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
                b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, p.levels, 0, 1};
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
        info.magFilter = info.minFilter = VK_FILTER_LINEAR;
        info.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
        info.addressModeU = info.addressModeV = info.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
        info.maxLod = VK_LOD_CLAMP_NONE;
        info.anisotropyEnable = anisotropy && p.onEdge > 1;
        info.maxAnisotropy = std::min(p.onEdge, properties.limits.maxSamplerAnisotropy);
        VkSampler sampler;
        Must(vkCreateSampler(device, &info, nullptr, &sampler), "a sampler");
        Later([=] { vkDestroySampler(device, sampler, nullptr); });
        return {sampler, image.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    }

    // Makes all that a draw needs, and gives back what draws it. With `out` it writes the corners there instead.
    Step Prepare(const Draw& d, const Buffer* out)
    {
        const VkPipeline pipeline = Pipeline(d, out != nullptr);
        const Buffer rows = MakeBuffer(d.mesh->rows.size(), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, d.mesh->rows.data());
        const Buffer numbers =
            MakeBuffer(d.mesh->triangles.size() * 2, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, d.mesh->triangles.data());
        const VkDescriptorPoolSize sizes[] = {{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 2},
                                              {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1}};
        VkDescriptorPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        poolInfo.maxSets = 3;
        poolInfo.poolSizeCount = 2;
        poolInfo.pPoolSizes = sizes;
        VkDescriptorPool pool;
        Must(vkCreateDescriptorPool(device, &poolInfo, nullptr, &pool), "a set");
        Later([=] { vkDestroyDescriptorPool(device, pool, nullptr); });

        VkDescriptorSet given[3] = {};
        const auto give =
            [&](std::uint32_t set, const VkDescriptorBufferInfo* buffer, const VkDescriptorImageInfo* image)
        {
            VkDescriptorSetAllocateInfo info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
            info.descriptorPool = pool;
            info.descriptorSetCount = 1;
            info.pSetLayouts = &sets[set];
            Must(vkAllocateDescriptorSets(device, &info, &given[set]), "a set");
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            write.dstSet = given[set];
            write.descriptorCount = 1;
            write.descriptorType =
                buffer ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER : VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            write.pBufferInfo = buffer;
            write.pImageInfo = image;
            vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
        };
        if (HasBones(d.shape))
        {
            const Buffer bones =
                MakeBuffer(d.boneRows.size() * 4, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, d.boneRows.data());
            const VkDescriptorBufferInfo info{bones.buffer, 0, VK_WHOLE_SIZE};
            give(BONES_SET, &info, nullptr);
        }
        if (HasHoles(d.shape) && !out)
        {
            const VkDescriptorImageInfo info = Load(*d.picture);
            give(PICTURE_SET, nullptr, &info);
        }
        if (out)
        {
            const VkDescriptorBufferInfo info{out->buffer, 0, VK_WHOLE_SIZE};
            give(CORNERS_SET, &info, nullptr);
        }
        const VkDescriptorSet bonesSet = given[0], pictureSet = given[1], cornersSet = given[2];
        const Numbers n = d.numbers;
        const std::uint32_t bytes = BytesOf(d.shape), count = static_cast<std::uint32_t>(d.mesh->triangles.size());
        const std::uint32_t vertices = d.mesh->Rows();
        return [=](VkCommandBuffer c)
        {
            vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
            const VkDescriptorSet all[3] = {bonesSet, pictureSet, cornersSet};
            for (std::uint32_t i = 0; i < 3; ++i)
                if (all[i])
                    vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, i, 1, &all[i], 0, nullptr);
            vkCmdPushConstants(c, layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, bytes, &n);
            const VkDeviceSize zero = 0;
            vkCmdBindVertexBuffers(c, 0, 1, &rows.buffer, &zero);
            if (cornersSet)
            {
                vkCmdDraw(c, vertices, 1, 0, 0);
                return;
            }
            vkCmdBindIndexBuffer(c, numbers.buffer, 0, VK_INDEX_TYPE_UINT16);
            vkCmdDrawIndexed(c, count, 1, 0, 0, 0);
        };
    }

    VkInstance instance = VK_NULL_HANDLE;
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    VkPhysicalDeviceProperties properties{};
    VkPhysicalDeviceMemoryProperties memories{};
    VkDevice device = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    VkCommandPool commands = VK_NULL_HANDLE;
    VkRenderPass pass = VK_NULL_HANDLE;
    VkDescriptorSetLayout sets[3] = {};
    VkPipelineLayout layout = VK_NULL_HANDLE;
    bool cornersToo = false, anisotropy = false, blocks = false;
    std::vector<std::function<void()>> tidy;
};
} // namespace

std::unique_ptr<Card> Card::Find(std::string& error)
{
    try
    {
        return std::make_unique<Real>();
    }
    catch (const std::exception& e)
    {
        error = e.what();
        return nullptr;
    }
}
} // namespace card
