#include "engine/gfx/vk.h"

namespace gb::gfx {

const char* resultName(VkResult r) {
    switch (r) {
        case VK_SUCCESS: return "SUCCESS";
        case VK_NOT_READY: return "NOT_READY";
        case VK_TIMEOUT: return "TIMEOUT";
        case VK_SUBOPTIMAL_KHR: return "SUBOPTIMAL";
        case VK_ERROR_OUT_OF_HOST_MEMORY: return "OUT_OF_HOST_MEMORY";
        case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "OUT_OF_DEVICE_MEMORY";
        case VK_ERROR_INITIALIZATION_FAILED: return "INITIALIZATION_FAILED";
        case VK_ERROR_DEVICE_LOST: return "DEVICE_LOST";
        case VK_ERROR_LAYER_NOT_PRESENT: return "LAYER_NOT_PRESENT";
        case VK_ERROR_EXTENSION_NOT_PRESENT: return "EXTENSION_NOT_PRESENT";
        case VK_ERROR_FEATURE_NOT_PRESENT: return "FEATURE_NOT_PRESENT";
        case VK_ERROR_INCOMPATIBLE_DRIVER: return "INCOMPATIBLE_DRIVER";
        case VK_ERROR_FORMAT_NOT_SUPPORTED: return "FORMAT_NOT_SUPPORTED";
        case VK_ERROR_SURFACE_LOST_KHR: return "SURFACE_LOST";
        case VK_ERROR_NATIVE_WINDOW_IN_USE_KHR: return "NATIVE_WINDOW_IN_USE";
        case VK_ERROR_OUT_OF_DATE_KHR: return "OUT_OF_DATE";
        default: return "VK_ERROR";
    }
}

u32 formatBlockBytes(VkFormat f, u32& bx, u32& by) {
    bx = by = 1;
    switch (f) {
        case VK_FORMAT_R8_UNORM:
        case VK_FORMAT_R8_UINT: return 1;
        case VK_FORMAT_R8G8_UNORM:
        case VK_FORMAT_R8G8_UINT:
        case VK_FORMAT_R16_UINT:
        case VK_FORMAT_R16_SFLOAT:
        case VK_FORMAT_D16_UNORM: return 2;
        case VK_FORMAT_R16G16B16A16_SFLOAT: return 8;
        case VK_FORMAT_ASTC_4x4_UNORM_BLOCK:
        case VK_FORMAT_ASTC_4x4_SRGB_BLOCK: bx = by = 4; return 16;
        case VK_FORMAT_ASTC_5x5_UNORM_BLOCK:
        case VK_FORMAT_ASTC_5x5_SRGB_BLOCK: bx = by = 5; return 16;
        case VK_FORMAT_ASTC_6x6_UNORM_BLOCK:
        case VK_FORMAT_ASTC_6x6_SRGB_BLOCK: bx = by = 6; return 16;
        case VK_FORMAT_ASTC_8x8_UNORM_BLOCK:
        case VK_FORMAT_ASTC_8x8_SRGB_BLOCK: bx = by = 8; return 16;
        default: return 4;
    }
}

static VKAPI_ATTR VkBool32 VKAPI_CALL dbgCb(
    VkDebugUtilsMessageSeverityFlagBitsEXT sev, VkDebugUtilsMessageTypeFlagsEXT, const VkDebugUtilsMessengerCallbackDataEXT* d, void*) {
    if (sev >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) logf("[vulkan] %s", d->pMessage);
    return VK_FALSE;
}

u32 Device::memType(u32 bits, VkMemoryPropertyFlags want, VkMemoryPropertyFlags avoid) {
    for (int pass = 0; pass < 2; pass++)
        for (u32 i = 0; i < mp_.memoryTypeCount; i++)
            if ((bits >> i & 1) && (mp_.memoryTypes[i].propertyFlags & want) == want && (pass || !(mp_.memoryTypes[i].propertyFlags & avoid)))
                return i;
    return ~0u;
}

bool Device::init(bool headless, bool validation, const SurfaceFn& surf, std::string& err) {
    std::vector<const char*> ext, layers;
    if (!headless) {
        ext.push_back(VK_KHR_SURFACE_EXTENSION_NAME);
#ifdef __ANDROID__
        ext.push_back(VK_KHR_ANDROID_SURFACE_EXTENSION_NAME);
#else
        ext.push_back(VK_EXT_HEADLESS_SURFACE_EXTENSION_NAME);  // 検証用: 画面のない窓
#endif
    }
    if (validation) {
        u32 n = 0;
        vkEnumerateInstanceLayerProperties(&n, nullptr);
        std::vector<VkLayerProperties> lp(n);
        vkEnumerateInstanceLayerProperties(&n, lp.data());
        for (auto& l : lp)
            if (!strcmp(l.layerName, "VK_LAYER_KHRONOS_validation")) {
                layers.push_back("VK_LAYER_KHRONOS_validation");
                ext.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
            }
    }
    VkApplicationInfo ai{VK_STRUCTURE_TYPE_APPLICATION_INFO, nullptr, "World GBOX", 1, "GBOX Engine", 1, VK_API_VERSION_1_3};
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ici.pApplicationInfo = &ai;
    ici.enabledExtensionCount = (u32)ext.size();
    ici.ppEnabledExtensionNames = ext.data();
    ici.enabledLayerCount = (u32)layers.size();
    ici.ppEnabledLayerNames = layers.data();
    VkResult r = vkCreateInstance(&ici, nullptr, &inst);
    if (r != VK_SUCCESS) {
        err = fmt("vkCreateInstance: %s", resultName(r));
        return false;
    }
    if (!layers.empty()) {
        auto f = (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(inst, "vkCreateDebugUtilsMessengerEXT");
        VkDebugUtilsMessengerCreateInfoEXT di{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
        di.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
        di.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT;
        di.pfnUserCallback = dbgCb;
        if (f) f(inst, &di, nullptr, &dbg_);
    }
    if (!headless && surf) {
        surface = surf(inst);
        if (!surface) {
            err = "窓を作れません (VkSurfaceKHR)";
            return false;
        }
    }

    u32 n = 0;
    vkEnumeratePhysicalDevices(inst, &n, nullptr);
    std::vector<VkPhysicalDevice> pds(n);
    vkEnumeratePhysicalDevices(inst, &n, pds.data());
    for (auto p : pds) {
        VkPhysicalDeviceProperties pr;
        vkGetPhysicalDeviceProperties(p, &pr);
        if (pr.apiVersion < VK_API_VERSION_1_3) continue;
        u32 qn = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(p, &qn, nullptr);
        std::vector<VkQueueFamilyProperties> qp(qn);
        vkGetPhysicalDeviceQueueFamilyProperties(p, &qn, qp.data());
        for (u32 i = 0; i < qn; i++) {
            if (!(qp[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)) continue;
            VkBool32 ps = VK_TRUE;
            if (surface) vkGetPhysicalDeviceSurfaceSupportKHR(p, i, surface, &ps);
            if (!ps) continue;
            pd = p;
            qf = i;
            caps.name = pr.deviceName;
            caps.api = pr.apiVersion;
            caps.driver = pr.driverVersion;
            caps.vendor = pr.vendorID;
            caps.integrated = pr.deviceType != VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU;
            caps.aniso = pr.limits.maxSamplerAnisotropy;
            caps.timestampNs = qp[i].timestampValidBits ? pr.limits.timestampPeriod : 0;
            caps.ssboAlign = tmax<VkDeviceSize>(16, pr.limits.minStorageBufferOffsetAlignment);
            caps.uboAlign = tmax<VkDeviceSize>(16, pr.limits.minUniformBufferOffsetAlignment);
            VkSampleCountFlags sc = pr.limits.framebufferColorSampleCounts & pr.limits.framebufferDepthSampleCounts;
            caps.maxSamples = sc & VK_SAMPLE_COUNT_4_BIT ? 4 : (sc & VK_SAMPLE_COUNT_2_BIT ? 2 : 1);
            break;
        }
        if (pd) break;
    }
    if (!pd) {
        err = "Vulkan 1.3 対応の GPU が見つかりません";
        return false;
    }
    vkGetPhysicalDeviceMemoryProperties(pd, &mp_);

    VkPhysicalDeviceVulkan13Features h13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
    VkPhysicalDeviceFeatures2 have{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &h13};
    vkGetPhysicalDeviceFeatures2(pd, &have);
    if (!h13.dynamicRendering || !h13.synchronization2) {
        err = "dynamicRendering / synchronization2 がありません";
        return false;
    }
    caps.astc = have.features.textureCompressionASTC_LDR;
    caps.bc = have.features.textureCompressionBC;
    VkPhysicalDeviceVulkan13Features f13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
    f13.dynamicRendering = VK_TRUE;
    f13.synchronization2 = VK_TRUE;
    VkPhysicalDeviceFeatures2 f2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &f13};
    f2.features.samplerAnisotropy = have.features.samplerAnisotropy;
    f2.features.textureCompressionASTC_LDR = have.features.textureCompressionASTC_LDR;
    if (!have.features.samplerAnisotropy) caps.aniso = 1;
    f32 prio = 1.f;
    VkDeviceQueueCreateInfo qi{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, nullptr, 0, qf, 1, &prio};
    std::vector<const char*> dext;
    if (!headless) dext.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    VkDeviceCreateInfo di{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &f2};
    di.queueCreateInfoCount = 1;
    di.pQueueCreateInfos = &qi;
    di.enabledExtensionCount = (u32)dext.size();
    di.ppEnabledExtensionNames = dext.data();
    r = vkCreateDevice(pd, &di, nullptr, &dev);
    if (r != VK_SUCCESS) {
        err = fmt("vkCreateDevice: %s", resultName(r));
        return false;
    }
    vkGetDeviceQueue(dev, qf, 0, &q);

    VkPipelineCacheCreateInfo pc{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO, nullptr, 0, cacheData_.size(), cacheData_.data()};
    if (vkCreatePipelineCache(dev, &pc, nullptr, &cache_) != VK_SUCCESS) {
        pc.initialDataSize = 0;
        VKC(vkCreatePipelineCache(dev, &pc, nullptr, &cache_));
    }
    cacheData_.clear();

    for (auto& f : frames_) {
        VkCommandPoolCreateInfo cp{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, nullptr, VK_COMMAND_POOL_CREATE_TRANSIENT_BIT, qf};
        VKC(vkCreateCommandPool(dev, &cp, nullptr, &f.pool));
        VkCommandBufferAllocateInfo ca{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, f.pool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
        VKC(vkAllocateCommandBuffers(dev, &ca, &f.cmd));
        VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, nullptr, VK_FENCE_CREATE_SIGNALED_BIT};
        VKC(vkCreateFence(dev, &fi, nullptr, &f.fence));
        VkSemaphoreCreateInfo si{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VKC(vkCreateSemaphore(dev, &si, nullptr, &f.acquire));
        f.ring =
            createBuffer(ringSize_, VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, true);
        VkQueryPoolCreateInfo qpi{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO, nullptr, 0, VK_QUERY_TYPE_TIMESTAMP, 32, 0};
        VKC(vkCreateQueryPool(dev, &qpi, nullptr, &f.queries));
    }
    VkCommandPoolCreateInfo cp{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, nullptr, VK_COMMAND_POOL_CREATE_TRANSIENT_BIT, qf};
    VKC(vkCreateCommandPool(dev, &cp, nullptr, &immPool_));
    logf("GPU: %s, Vulkan %u.%u.%u, ASTC %d, MSAA x%u", caps.name.c_str(), VK_API_VERSION_MAJOR(caps.api), VK_API_VERSION_MINOR(caps.api),
        VK_API_VERSION_PATCH(caps.api), caps.astc, caps.maxSamples);
    return true;
}

void Device::shutdown() {
    if (dev) {
        vkDeviceWaitIdle(dev);
        for (auto& f : frames_) {
            for (auto& t : f.trash) t();
            f.trash.clear();
            destroyNow(f.ring);
            vkDestroyQueryPool(dev, f.queries, nullptr);
            vkDestroySemaphore(dev, f.acquire, nullptr);
            vkDestroyFence(dev, f.fence, nullptr);
            vkDestroyCommandPool(dev, f.pool, nullptr);
            f = Frame{};
        }
        vkDestroyCommandPool(dev, immPool_, nullptr);
        vkDestroyPipelineCache(dev, cache_, nullptr);
        vkDestroyDevice(dev, nullptr);
    }
    if (inst) {
        if (surface) vkDestroySurfaceKHR(inst, surface, nullptr);
        if (dbg_)
            if (auto f = (PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(inst, "vkDestroyDebugUtilsMessengerEXT")) f(inst, dbg_, nullptr);
        vkDestroyInstance(inst, nullptr);
    }
    dev = VK_NULL_HANDLE;
    inst = VK_NULL_HANDLE;
    surface = VK_NULL_HANDLE;
    dbg_ = VK_NULL_HANDLE;
    cache_ = VK_NULL_HANDLE;
    immPool_ = VK_NULL_HANDLE;
    pd = VK_NULL_HANDLE;
    frameNo_ = 0;
}

Buffer Device::createBuffer(u64 size, VkBufferUsageFlags usage, bool host) {
    Buffer b;
    b.size = size;
    VkBufferCreateInfo ci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, nullptr, 0, size, usage, VK_SHARING_MODE_EXCLUSIVE, 0, nullptr};
    VKC(vkCreateBuffer(dev, &ci, nullptr, &b.h));
    VkMemoryRequirements mr;
    vkGetBufferMemoryRequirements(dev, b.h, &mr);
    u32 t = ~0u;
    if (host) {
        // 携帯端末は CPU と GPU がメモリを共有するので、端末ローカルかつ CPU 可視を優先する
        t = memType(
            mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        if (t == ~0u) t = memType(mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    } else
        t = memType(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
    GB_CHECK(t != ~0u, "no memory type for buffer");
    VkMemoryAllocateInfo mi{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, mr.size, t};
    VKC(vkAllocateMemory(dev, &mi, nullptr, &b.mem));
    VKC(vkBindBufferMemory(dev, b.h, b.mem, 0));
    if (host) VKC(vkMapMemory(dev, b.mem, 0, VK_WHOLE_SIZE, 0, (void**)&b.map));
    return b;
}

VkImageView Device::createView(const Image& im, u32 baseMip, u32 mips, bool array) {
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vi.image = im.h;
    vi.viewType = array ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D;
    vi.format = im.fmt;
    vi.subresourceRange = {im.aspect, baseMip, mips, 0, im.layers};
    VkImageView v;
    VKC(vkCreateImageView(dev, &vi, nullptr, &v));
    return v;
}

Image Device::createImage(const ImageDesc& d) {
    Image im;
    im.fmt = d.fmt;
    im.w = d.w;
    im.ht = d.h;
    im.layers = d.layers;
    im.mips = d.mips;
    bool depth = d.fmt == VK_FORMAT_D32_SFLOAT || d.fmt == VK_FORMAT_D16_UNORM || d.fmt == VK_FORMAT_X8_D24_UNORM_PACK32;
    im.aspect = depth ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
    VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ci.imageType = VK_IMAGE_TYPE_2D;
    ci.format = d.fmt;
    ci.extent = {d.w, d.h, 1};
    ci.mipLevels = d.mips;
    ci.arrayLayers = d.layers;
    ci.samples = (VkSampleCountFlagBits)d.samples;
    ci.tiling = VK_IMAGE_TILING_OPTIMAL;
    ci.usage = d.usage | (d.transient ? VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT : 0);
    VKC(vkCreateImage(dev, &ci, nullptr, &im.h));
    VkMemoryRequirements mr;
    vkGetImageMemoryRequirements(dev, im.h, &mr);
    u32 t = d.transient ? memType(mr.memoryTypeBits, VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT) : ~0u;
    if (t == ~0u) t = memType(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
    GB_CHECK(t != ~0u, "no memory type for image");
    VkMemoryDedicatedAllocateInfo da{VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO, nullptr, im.h, VK_NULL_HANDLE};
    VkMemoryAllocateInfo mi{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, &da, mr.size, t};
    VKC(vkAllocateMemory(dev, &mi, nullptr, &im.mem));
    VKC(vkBindImageMemory(dev, im.h, im.mem, 0));
    im.view = createView(im, 0, d.mips, d.array || d.layers > 1);
    return im;
}

void Device::destroyNow(Buffer& b) {
    if (b.h) {
        vkDestroyBuffer(dev, b.h, nullptr);
        vkFreeMemory(dev, b.mem, nullptr);
    }
    b = Buffer{};
}
void Device::destroyNow(Image& i) {
    if (i.h) {
        vkDestroyImageView(dev, i.view, nullptr);
        if (i.mem) {
            vkDestroyImage(dev, i.h, nullptr);
            vkFreeMemory(dev, i.mem, nullptr);
        }
    }
    i = Image{};
}
void Device::destroyLater(Buffer& b) {
    if (b.h) later([this, c = b]() mutable { destroyNow(c); });
    b = Buffer{};
}
void Device::destroyLater(Image& i) {
    if (i.h) later([this, c = i]() mutable { destroyNow(c); });
    i = Image{};
}

VkPipelineLayout Device::createLayout(std::initializer_list<VkDescriptorSetLayout> sets, u32 pushBytes) {
    VkPushConstantRange pr{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, pushBytes};
    VkPipelineLayoutCreateInfo ci{
        VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, (u32)sets.size(), sets.begin(), pushBytes ? 1u : 0u, &pr};
    VkPipelineLayout l;
    VKC(vkCreatePipelineLayout(dev, &ci, nullptr, &l));
    return l;
}

VkPipeline Device::createPipeline(const PipelineDesc& d, VkPipelineLayout layout) {
    VkShaderModule mods[2];
    std::string_view names[2] = {d.vs, d.fs};
    for (int i = 0; i < 2; i++) {
        const ShaderBlob* sb = nullptr;
        for (int k = 0; k < SHADER_COUNT; k++)
            if (SHADERS[k].name == names[i]) sb = &SHADERS[k];
        GB_CHECK(sb, "shader %.*s not found", (int)names[i].size(), names[i].data());
        VkShaderModuleCreateInfo mi{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, nullptr, 0, sb->bytes, sb->code};
        VKC(vkCreateShaderModule(dev, &mi, nullptr, &mods[i]));
    }
    VkSpecializationMapEntry me[4];
    for (u32 i = 0; i < 4; i++) me[i] = {i, i * 4, 4};
    VkSpecializationInfo sp{4, me, sizeof d.spec, d.spec.data()};
    VkPipelineShaderStageCreateInfo st[2]{};
    for (int i = 0; i < 2; i++) {
        st[i].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        st[i].stage = i ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_VERTEX_BIT;
        st[i].module = mods[i];
        st[i].pName = "main";
        st[i].pSpecializationInfo = &sp;
    }
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, nullptr, 0,
        d.strip ? VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_FALSE};
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, nullptr, 0, 1, nullptr, 1, nullptr};
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = VK_CULL_MODE_NONE;
    rs.lineWidth = 1;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples = (VkSampleCountFlagBits)d.samples;
    ms.alphaToCoverageEnable = d.alphaToCoverage;
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    ds.depthTestEnable = d.depthTest;
    ds.depthWriteEnable = d.depthWrite;
    ds.depthCompareOp = d.cmp;
    VkPipelineColorBlendAttachmentState ba{};
    ba.colorWriteMask = 0xf;
    ba.colorBlendOp = ba.alphaBlendOp = VK_BLEND_OP_ADD;
    switch (d.blend) {
        case Blend::Opaque: break;
        case Blend::Alpha:
            ba.blendEnable = VK_TRUE;
            ba.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
            ba.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            ba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            ba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            break;
        case Blend::Premul:
            ba.blendEnable = VK_TRUE;
            ba.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
            ba.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            ba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            ba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            break;
        case Blend::Add:
            ba.blendEnable = VK_TRUE;
            ba.srcColorBlendFactor = ba.dstColorBlendFactor = ba.srcAlphaBlendFactor = ba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            break;
        case Blend::Max:
            ba.blendEnable = VK_TRUE;
            ba.srcColorBlendFactor = ba.dstColorBlendFactor = ba.srcAlphaBlendFactor = ba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            ba.colorBlendOp = ba.alphaBlendOp = VK_BLEND_OP_MAX;
            break;
    }
    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    cb.attachmentCount = d.color ? 1 : 0;
    cb.pAttachments = &ba;
    VkDynamicState dyn[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dy{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, nullptr, 0, 2, dyn};
    VkPipelineRenderingCreateInfo rc{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
    rc.colorAttachmentCount = d.color ? 1 : 0;
    rc.pColorAttachmentFormats = &d.color;
    rc.depthAttachmentFormat = d.depth;
    VkGraphicsPipelineCreateInfo gi{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, &rc};
    gi.stageCount = 2;
    gi.pStages = st;
    gi.pVertexInputState = &vi;
    gi.pInputAssemblyState = &ia;
    gi.pViewportState = &vp;
    gi.pRasterizationState = &rs;
    gi.pMultisampleState = &ms;
    gi.pDepthStencilState = &ds;
    gi.pColorBlendState = &cb;
    gi.pDynamicState = &dy;
    gi.layout = layout;
    VkPipeline p;
    VKC(vkCreateGraphicsPipelines(dev, cache_, 1, &gi, nullptr, &p));
    for (auto m : mods) vkDestroyShaderModule(dev, m, nullptr);
    return p;
}

Frame& Device::beginFrame() {
    Frame& f = cur();
    // 前の仕事が終わるまで、必ず待つ (途中で進むと、GPU が使っている物を書きかえてしまう)。GPU が本当に止まったときは、ドライバーが DEVICE_LOST を返す
    for (int k = 1; !lost; k++) {
        const VkResult r = vkWaitForFences(dev, 1, &f.fence, VK_TRUE, 3'000'000'000ull);
        if (r == VK_SUCCESS) break;
        if (r != VK_TIMEOUT) {
            lost = true;
            logf("vkWaitForFences: %s", resultName(r));
        } else if (onSlow && !(k & (k - 1)))
            onSlow(k * 3);
    }
    for (auto& t : f.trash) t();
    f.trash.clear();
    vkResetCommandPool(dev, f.pool, 0);
    f.ringPos = 0;
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, nullptr, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT, nullptr};
    VKC(vkBeginCommandBuffer(f.cmd, &bi));
    vkCmdResetQueryPool(f.cmd, f.queries, 0, 32);
    f.queryDone = f.queryCount;
    f.queryCount = 0;  // 前の回の分は、この命令が動くまで読める
    return f;
}

void Device::submit(VkSemaphore wait, VkSemaphore signal) {
    Frame& f = cur();
    VKC(vkEndCommandBuffer(f.cmd));
    vkResetFences(dev, 1, &f.fence);
    VkCommandBufferSubmitInfo cs{VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO, nullptr, f.cmd, 0};
    VkSemaphoreSubmitInfo ws{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, nullptr, wait, 0, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, 0};
    VkSemaphoreSubmitInfo ss{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, nullptr, signal, 0, VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT, 0};
    VkSubmitInfo2 si{VK_STRUCTURE_TYPE_SUBMIT_INFO_2};
    si.commandBufferInfoCount = 1;
    si.pCommandBufferInfos = &cs;
    if (wait) {
        si.waitSemaphoreInfoCount = 1;
        si.pWaitSemaphoreInfos = &ws;
    }
    if (signal) {
        si.signalSemaphoreInfoCount = 1;
        si.pSignalSemaphoreInfos = &ss;
    }
    VkResult r = vkQueueSubmit2(q, 1, &si, f.fence);
    if (r != VK_SUCCESS) {
        logf("vkQueueSubmit2: %s", resultName(r));
        lost = true;
    }
}

RingAlloc Device::ring(u64 bytes, u64 align) {
    Frame& f = cur();
    u64 o = (f.ringPos + align - 1) / align * align;
    if (o + bytes > f.ring.size) return {};
    f.ringPos = o + bytes;
    return {f.ring.map + o, (u32)o};
}

void Device::immediate(const std::function<void(VkCommandBuffer)>& fn) {
    VkCommandBufferAllocateInfo ca{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, immPool_, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
    VkCommandBuffer c;
    VKC(vkAllocateCommandBuffers(dev, &ca, &c));
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, nullptr, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT, nullptr};
    VKC(vkBeginCommandBuffer(c, &bi));
    fn(c);
    VKC(vkEndCommandBuffer(c));
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.commandBufferCount = 1;
    si.pCommandBuffers = &c;
    VKC(vkQueueSubmit(q, 1, &si, VK_NULL_HANDLE));
    VKC(vkQueueWaitIdle(q));
    vkFreeCommandBuffers(dev, immPool_, 1, &c);
}

std::vector<u8> Device::saveCache() {
    size_t n = 0;
    std::vector<u8> d;
    if (dev && vkGetPipelineCacheData(dev, cache_, &n, nullptr) == VK_SUCCESS) {
        d.resize(n);
        if (vkGetPipelineCacheData(dev, cache_, &n, d.data()) != VK_SUCCESS)
            d.clear();
        else
            d.resize(n);
    }
    return d;
}

static void useState(Use u, VkImageLayout& l, VkPipelineStageFlags2& s, VkAccessFlags2& a) {
    switch (u) {
        case Use::Sample:
            l = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            s = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT;
            a = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
            break;
        case Use::Color:
            l = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            s = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
            a = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT;
            break;
        case Use::Depth:
            l = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
            s = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
            a = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            break;
        case Use::CopyDst:
            l = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            s = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
            a = VK_ACCESS_2_TRANSFER_WRITE_BIT;
            break;
        case Use::CopySrc:
            l = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            s = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
            a = VK_ACCESS_2_TRANSFER_READ_BIT;
            break;
        case Use::Present:
            l = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
            s = VK_PIPELINE_STAGE_2_NONE;
            a = 0;
            break;
    }
}
static bool makeBarrier(Image& im, Use u, bool discard, VkImageMemoryBarrier2& b) {
    VkImageLayout l;
    VkPipelineStageFlags2 s;
    VkAccessFlags2 a;
    useState(u, l, s, a);
    bool read = u == Use::Sample || u == Use::CopySrc || u == Use::Present;
    if (im.layout == l && read && (im.stage & s) == s && !discard) return false;
    b = {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
    b.srcStageMask = im.stage;
    b.srcAccessMask = im.access;
    b.dstStageMask = s;
    b.dstAccessMask = a;
    b.oldLayout = discard ? VK_IMAGE_LAYOUT_UNDEFINED : im.layout;
    b.newLayout = l;
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = im.h;
    b.subresourceRange = {im.aspect, 0, VK_REMAINING_MIP_LEVELS, 0, VK_REMAINING_ARRAY_LAYERS};
    im.layout = l;
    im.stage = s;
    im.access = a;
    return true;
}
void transition(VkCommandBuffer cmd, Image& im, Use u, bool discard) {
    VkImageMemoryBarrier2 b;
    if (!makeBarrier(im, u, discard, b)) return;
    VkDependencyInfo d{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    d.imageMemoryBarrierCount = 1;
    d.pImageMemoryBarriers = &b;
    vkCmdPipelineBarrier2(cmd, &d);
}
void transition(VkCommandBuffer cmd, std::initializer_list<std::pair<Image*, Use>> list) {
    VkImageMemoryBarrier2 b[16];
    u32 n = 0;
    for (auto& p : list)
        if (n < 16 && makeBarrier(*p.first, p.second, false, b[n])) n++;
    if (!n) return;
    VkDependencyInfo d{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    d.imageMemoryBarrierCount = n;
    d.pImageMemoryBarriers = b;
    vkCmdPipelineBarrier2(cmd, &d);
}

void beginRender(VkCommandBuffer cmd, const Target& t) {
    VkRenderingAttachmentInfo c{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO}, d{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    VkRenderingInfo ri{VK_STRUCTURE_TYPE_RENDERING_INFO};
    const Image* sz = t.color ? t.color : t.depth;
    ri.renderArea = {{0, 0}, {sz->w, sz->ht}};
    ri.layerCount = 1;
    if (t.color) {
        c.imageView = t.color->view;
        c.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        c.loadOp = t.clear ? VK_ATTACHMENT_LOAD_OP_CLEAR : (t.load ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_DONT_CARE);
        c.storeOp = t.resolve ? VK_ATTACHMENT_STORE_OP_DONT_CARE : VK_ATTACHMENT_STORE_OP_STORE;
        c.clearValue.color = {{t.clearColor.x, t.clearColor.y, t.clearColor.z, t.clearColor.w}};
        if (t.resolve) {
            c.resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT;
            c.resolveImageView = t.resolve->view;
            c.resolveImageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        }
        ri.colorAttachmentCount = 1;
        ri.pColorAttachments = &c;
    }
    if (t.depth) {
        d.imageView = t.depth->view;
        d.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
        d.loadOp = t.load ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR;
        d.storeOp = t.keep ? VK_ATTACHMENT_STORE_OP_STORE : VK_ATTACHMENT_STORE_OP_DONT_CARE;
        d.clearValue.depthStencil = {t.clearDepth, 0};
        ri.pDepthAttachment = &d;
    }
    vkCmdBeginRendering(cmd, &ri);
    VkViewport vp{0, 0, (f32)sz->w, (f32)sz->ht, 0, 1};
    VkRect2D sc{{0, 0}, {sz->w, sz->ht}};
    vkCmdSetViewport(cmd, 0, 1, &vp);
    vkCmdSetScissor(cmd, 0, 1, &sc);
}

bool Swapchain::create(Device& d, u32 ww, u32 hh, bool vsync) {
    VkSwapchainKHR old = sc_;
    VkSurfaceCapabilitiesKHR sc;
    if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(d.pd, d.surface, &sc) != VK_SUCCESS) return false;
    u32 n = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(d.pd, d.surface, &n, nullptr);
    std::vector<VkSurfaceFormatKHR> sf(n);
    vkGetPhysicalDeviceSurfaceFormatsKHR(d.pd, d.surface, &n, sf.data());
    if (sf.empty()) return false;
    VkSurfaceFormatKHR pick = sf[0];
    for (auto& f : sf)
        if (f.format == VK_FORMAT_R8G8B8A8_UNORM && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) pick = f;
    vkGetPhysicalDeviceSurfacePresentModesKHR(d.pd, d.surface, &n, nullptr);
    std::vector<VkPresentModeKHR> pm(n);
    vkGetPhysicalDeviceSurfacePresentModesKHR(d.pd, d.surface, &n, pm.data());
    VkPresentModeKHR mode = VK_PRESENT_MODE_FIFO_KHR;
    if (!vsync)
        for (auto m : pm)
            if (m == VK_PRESENT_MODE_MAILBOX_KHR) mode = m;
    // 端末の回転は自分で行い (pre-rotation)、合成側の余分な回転処理をなくす
    VkExtent2D e = sc.currentExtent;
    if (e.width == ~0u) e = {ww, hh};
    if (!e.width || !e.height) return false;
    VkSurfaceTransformFlagBitsKHR tr = sc.currentTransform;
    rot = tr == VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR
        ? 1
        : (tr == VK_SURFACE_TRANSFORM_ROTATE_180_BIT_KHR ? 2 : (tr == VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR ? 3 : 0));
    if (rot & 1) std::swap(e.width, e.height);
    VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    ci.surface = d.surface;
    ci.minImageCount = tmax(sc.minImageCount, 3u);
    if (sc.maxImageCount) ci.minImageCount = tmin(ci.minImageCount, sc.maxImageCount);
    ci.imageFormat = pick.format;
    ci.imageColorSpace = pick.colorSpace;
    ci.imageExtent = e;
    ci.imageArrayLayers = 1;
    ci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    ci.preTransform = tr;
    ci.compositeAlpha =
        sc.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR ? VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR : VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
    ci.presentMode = mode;
    ci.clipped = VK_TRUE;
    ci.oldSwapchain = old;
    VkSwapchainKHR ns;
    VkResult r = vkCreateSwapchainKHR(d.dev, &ci, nullptr, &ns);
    if (r != VK_SUCCESS) {
        logf("vkCreateSwapchainKHR: %s", resultName(r));
        return false;
    }
    destroy(d);
    sc_ = ns;
    w = e.width;
    h = e.height;
    fmt = pick.format;
    vkGetSwapchainImagesKHR(d.dev, sc_, &n, nullptr);
    std::vector<VkImage> im(n);
    vkGetSwapchainImagesKHR(d.dev, sc_, &n, im.data());
    for (auto v : im) {
        Image i;
        i.h = v;
        i.fmt = fmt;
        i.w = w;
        i.ht = h;
        i.view = d.createView(i, 0, 1, false);
        imgs_.push_back(i);
        VkSemaphoreCreateInfo si{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VkSemaphore s;
        VKC(vkCreateSemaphore(d.dev, &si, nullptr, &s));
        done_.push_back(s);
    }
    stale = false;
    logf("swapchain %ux%u rot %d x%u", w, h, rot, n);
    return true;
}
bool Swapchain::changed(Device& d) {
    stale = false;
    VkSurfaceCapabilitiesKHR sc;
    if (!sc_ || vkGetPhysicalDeviceSurfaceCapabilitiesKHR(d.pd, d.surface, &sc) != VK_SUCCESS) return false;
    const VkSurfaceTransformFlagBitsKHR tr = sc.currentTransform;
    const int now = tr == VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR
        ? 1
        : (tr == VK_SURFACE_TRANSFORM_ROTATE_180_BIT_KHR ? 2 : (tr == VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR ? 3 : 0));
    VkExtent2D e = sc.currentExtent;
    if (now & 1) std::swap(e.width, e.height);
    return now != rot || (sc.currentExtent.width != ~0u && e.width && (e.width != w || e.height != h));
}
void Swapchain::destroy(Device& d) {
    if (d.dev) d.waitIdle();
    for (auto& i : imgs_) d.destroyNow(i);
    for (auto s : done_) vkDestroySemaphore(d.dev, s, nullptr);
    imgs_.clear();
    done_.clear();
    if (sc_) vkDestroySwapchainKHR(d.dev, sc_, nullptr);
    sc_ = VK_NULL_HANDLE;
}
int Swapchain::acquire(Device& d, VkSemaphore sem) {
    u32 i = 0;
    VkResult r = vkAcquireNextImageKHR(d.dev, sc_, 1'000'000'000ull, sem, VK_NULL_HANDLE, &i);
    if (r == VK_SUBOPTIMAL_KHR) stale = true;
    if (r == VK_SUCCESS || r == VK_SUBOPTIMAL_KHR) {
        imgs_[i].layout = VK_IMAGE_LAYOUT_UNDEFINED;
        imgs_[i].stage = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        imgs_[i].access = 0;
        return (int)i;
    }
    if (r != VK_TIMEOUT) logf("acquire: %s", resultName(r));
    late = r == VK_TIMEOUT;
    return -1;
}
bool Swapchain::present(Device& d, u32 i) {
    VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    pi.waitSemaphoreCount = 1;
    pi.pWaitSemaphores = &done_[i];
    pi.swapchainCount = 1;
    pi.pSwapchains = &sc_;
    pi.pImageIndices = &i;
    VkResult r = vkQueuePresentKHR(d.q, &pi);
    if (r == VK_ERROR_DEVICE_LOST) d.lost = true;
    if (r == VK_SUBOPTIMAL_KHR) stale = true;
    return r == VK_SUCCESS || r == VK_SUBOPTIMAL_KHR;
}

}  // namespace gb::gfx
