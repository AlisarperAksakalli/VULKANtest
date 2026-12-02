#pragma once
namespace fs = std::filesystem;

const std::string configPath = "assets/config.txt";
namespace init {
    struct SwapData {
        VkSwapchainKHR              swapchain = VK_NULL_HANDLE;
        std::vector<VkImageView>    views;
        std::vector<VkFramebuffer>  fbs;
        VkRenderPass                renderPass = VK_NULL_HANDLE;
        VkPipelineLayout            pipelineLayout = VK_NULL_HANDLE;
        VkPipeline                  pipeline = VK_NULL_HANDLE;
        VkImage                     depthImage = VK_NULL_HANDLE;
        VkDeviceMemory              depthMem = VK_NULL_HANDLE;
        VkImageView                 depthView = VK_NULL_HANDLE;
        VkExtent2D                  extent{};
        VkFormat                    depthFormat = VK_FORMAT_D32_SFLOAT;
    } swap;
    struct InitData {
        TextureData    woodTex;
        TexDescriptors woodDesc;
        TexPipeline    texPipe{};

        TextureData    burgerTex;
        TexDescriptors burgerDesc;
        TexPipeline    burgerPipe{};

        ObjTexMeshData myObj;
        TextureData    myObjTex;
        TexDescriptors myObjDesc;
        TexPipeline    myObjPipe{};

        ObjTexMeshData myObj2;
        TextureData    myObjTex2;
        TexDescriptors myObjDesc2;
        TexPipeline    myObjPipe2{};

        ObjTexMeshData myObj3;
        TextureData    myObjTex3;
        TexDescriptors myObjDesc3;
        TexPipeline    myObjPipe3{};

        std::function<void()> destroySwap;
        std::function<void(VkSwapchainKHR)> buildSwap;
    };

    

    static constexpr int WIDTH = 1920;
    static constexpr int HEIGHT = 1080;
    static constexpr int FRAMES = 2;   // frames in flight
    float fov;
    SDL_Window* window = nullptr;
    VkPhysicalDevice physDev = VK_NULL_HANDLE;
    uint32_t graphicsFamily = 0, presentFamily = 0;
	VkDevice device = VK_NULL_HANDLE;
    ImFont* bigFont = nullptr;
    ImFont* normalFont = nullptr;
    VkSurfaceKHR surface;
    
    int initSDL() {
        if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO))
        {
            fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
            return 1;
        }

        window = SDL_CreateWindow("Prototype Test", WIDTH, HEIGHT,
            SDL_WINDOW_VULKAN |
            SDL_WINDOW_RESIZABLE);
        if (!window) {
            fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
            return 1;
        }
        SDL_SetWindowRelativeMouseMode(window, true);
        return 42;
    }
    void destroySwapCall(VkDevice device) {
        vkDeviceWaitIdle(device);
        for (auto fb : swap.fbs)    vkDestroyFramebuffer(device, fb, nullptr);
        for (auto iv : swap.views)  vkDestroyImageView(device, iv, nullptr);
        if (swap.depthView) vkDestroyImageView(device, swap.depthView, nullptr);
        if (swap.depthImage) vkDestroyImage(device, swap.depthImage, nullptr);
        if (swap.depthMem)  vkFreeMemory(device, swap.depthMem, nullptr);
        if (swap.pipeline)       vkDestroyPipeline(device, swap.pipeline, nullptr);
        if (swap.pipelineLayout) vkDestroyPipelineLayout(device, swap.pipelineLayout, nullptr);
        if (swap.renderPass)     vkDestroyRenderPass(device, swap.renderPass, nullptr);
        if (swap.swapchain)      vkDestroySwapchainKHR(device, swap.swapchain, nullptr);
        swap = {};
    }
    void callBuildSwap(VkDevice device,
        VkPhysicalDevice physDev,
        VkSurfaceKHR surface,
        SwapData& swap,
        uint32_t graphicsFamily,
        uint32_t presentFamily,
        VkSwapchainKHR old) {
        // Surface caps
        VkSurfaceCapabilitiesKHR caps;
        vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physDev, surface, &caps);

        uint32_t fmtCount = 0;
        vkGetPhysicalDeviceSurfaceFormatsKHR(physDev, surface, &fmtCount, nullptr);
        std::vector<VkSurfaceFormatKHR> fmts(fmtCount);
        vkGetPhysicalDeviceSurfaceFormatsKHR(physDev, surface, &fmtCount, fmts.data());

        VkSurfaceFormatKHR chosen = fmts[0];
        for (auto& f : fmts)
            if (f.format == VK_FORMAT_B8G8R8A8_SRGB &&
                f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
            {
                chosen = f; break;
            }

        swap.extent = caps.currentExtent;
        if (swap.extent.width == 0xFFFFFFFF) {
            int w, h;
            SDL_GetWindowSizeInPixels(window, &w, &h);
            swap.extent = { (uint32_t)w, (uint32_t)h };
            swap.extent.width = std::clamp(swap.extent.width,
                caps.minImageExtent.width,
                caps.maxImageExtent.width);
            swap.extent.height = std::clamp(swap.extent.height,
                caps.minImageExtent.height,
                caps.maxImageExtent.height);
        }

        uint32_t imgCount = caps.minImageCount + 1;
        if (caps.maxImageCount > 0)
            imgCount = std::min(imgCount, caps.maxImageCount);

        // ---- Swapchain ----
        VkSwapchainCreateInfoKHR sci{ VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR };
        sci.surface = surface;
        sci.minImageCount = imgCount;
        sci.imageFormat = chosen.format;
        sci.imageColorSpace = chosen.colorSpace;
        sci.imageExtent = swap.extent;
        sci.imageArrayLayers = 1;
        sci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        uint32_t qfis[] = { graphicsFamily, presentFamily };
        if (graphicsFamily != presentFamily) {
            sci.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
            sci.queueFamilyIndexCount = 2;
            sci.pQueueFamilyIndices = qfis;
        }
        else {
            sci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        }
        sci.preTransform = caps.currentTransform;
        sci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        //sci.presentMode = VK_PRESENT_MODE_FIFO_KHR;
        uint32_t presentModeCount = 0;

        vkGetPhysicalDeviceSurfacePresentModesKHR(
            physDev,
            surface,
            &presentModeCount,
            nullptr
        );

        std::vector<VkPresentModeKHR> presentModes(presentModeCount);

        vkGetPhysicalDeviceSurfacePresentModesKHR(
            physDev,
            surface,
            &presentModeCount,
            presentModes.data()
        );

        /*bool mailboxSupported = false;

        for (VkPresentModeKHR mode : presentModes)
        {
            if (mode == VK_PRESENT_MODE_MAILBOX_KHR)
            {
                mailboxSupported = true;
                break;
            }
        }
        if (mailboxSupported)
            sci.presentMode = VK_PRESENT_MODE_MAILBOX_KHR;
        else
            sci.presentMode = VK_PRESENT_MODE_FIFO_KHR;*/
        auto supportsPresentMode = [&](VkPresentModeKHR desired) {
            return std::find(
                presentModes.begin(),
                presentModes.end(),
                desired
            ) != presentModes.end();
            };

        if (supportsPresentMode(VK_PRESENT_MODE_MAILBOX_KHR))
        {
            sci.presentMode = VK_PRESENT_MODE_MAILBOX_KHR;
        }
        else if (supportsPresentMode(VK_PRESENT_MODE_IMMEDIATE_KHR))
        {
            sci.presentMode = VK_PRESENT_MODE_IMMEDIATE_KHR;
        }
        else if (supportsPresentMode(VK_PRESENT_MODE_FIFO_RELAXED_KHR))
        {
            sci.presentMode = VK_PRESENT_MODE_FIFO_RELAXED_KHR;
        }
        else
        {
            // Guaranteed Vulkan fallback
            sci.presentMode = VK_PRESENT_MODE_FIFO_KHR;
        }
        sci.clipped = VK_TRUE;
        sci.oldSwapchain = old;
        VK_CHECK(vkCreateSwapchainKHR(device, &sci, nullptr, &swap.swapchain));
        if (old) vkDestroySwapchainKHR(device, old, nullptr);

        // ---- Image views ----
        uint32_t swImgCount = 0;
        vkGetSwapchainImagesKHR(device, swap.swapchain, &swImgCount, nullptr);
        std::vector<VkImage> swImages(swImgCount);
        vkGetSwapchainImagesKHR(device, swap.swapchain, &swImgCount, swImages.data());

        swap.views.resize(swImgCount);
        for (uint32_t i = 0; i < swImgCount; ++i) {
            VkImageViewCreateInfo ivCI{ VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
            ivCI.image = swImages[i];
            ivCI.viewType = VK_IMAGE_VIEW_TYPE_2D;
            ivCI.format = chosen.format;
            ivCI.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1 };
            VK_CHECK(vkCreateImageView(device, &ivCI, nullptr, &swap.views[i]));
        }

        // ---- Depth image ----
        {
            VkImageCreateInfo dici{ VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
            dici.imageType = VK_IMAGE_TYPE_2D;
            dici.format = swap.depthFormat;
            dici.extent = { swap.extent.width, swap.extent.height, 1 };
            dici.mipLevels = 1;
            dici.arrayLayers = 1;
            dici.samples = VK_SAMPLE_COUNT_1_BIT;
            dici.tiling = VK_IMAGE_TILING_OPTIMAL;
            dici.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
            VK_CHECK(vkCreateImage(device, &dici, nullptr, &swap.depthImage));

            VkMemoryRequirements mr;
            vkGetImageMemoryRequirements(device, swap.depthImage, &mr);
            VkMemoryAllocateInfo mai{ VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO };
            mai.allocationSize = mr.size;
            mai.memoryTypeIndex = find_memory_type(physDev, mr.memoryTypeBits,
                VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
            VK_CHECK(vkAllocateMemory(device, &mai, nullptr, &swap.depthMem));
            VK_CHECK(vkBindImageMemory(device, swap.depthImage, swap.depthMem, 0));

            VkImageViewCreateInfo divci{ VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
            divci.image = swap.depthImage;
            divci.viewType = VK_IMAGE_VIEW_TYPE_2D;
            divci.format = swap.depthFormat;
            divci.subresourceRange = { VK_IMAGE_ASPECT_DEPTH_BIT,0,1,0,1 };
            VK_CHECK(vkCreateImageView(device, &divci, nullptr, &swap.depthView));
        }

        // ---- Render pass ----
        VkAttachmentDescription colorAtt{};
        colorAtt.format = chosen.format;
        colorAtt.samples = VK_SAMPLE_COUNT_1_BIT;
        colorAtt.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        colorAtt.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        colorAtt.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        colorAtt.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        colorAtt.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        colorAtt.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

        VkAttachmentDescription depthAtt{};
        depthAtt.format = swap.depthFormat;
        depthAtt.samples = VK_SAMPLE_COUNT_1_BIT;
        depthAtt.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        depthAtt.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        depthAtt.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        depthAtt.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        depthAtt.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        depthAtt.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

        VkAttachmentReference colorRef{ 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
        VkAttachmentReference depthRef{ 1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL };

        VkSubpassDescription subpass{};
        subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpass.colorAttachmentCount = 1;
        subpass.pColorAttachments = &colorRef;
        subpass.pDepthStencilAttachment = &depthRef;

        VkSubpassDependency dep{};
        dep.srcSubpass = VK_SUBPASS_EXTERNAL;
        dep.dstSubpass = 0;
        dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
            VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
        dep.srcAccessMask = 0;
        dep.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
            VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
        dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
            VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

        VkAttachmentDescription atts[] = { colorAtt, depthAtt };
        VkClearValue clearColor = {};
        clearColor.color = { { 0.2f, 0.4f, 0.8f, 1.0f } }; // sky blue (RGBA)
        VkRenderPassCreateInfo rpCI{ VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO };
        rpCI.attachmentCount = 2;
        rpCI.pAttachments = atts;
        rpCI.subpassCount = 1;
        rpCI.pSubpasses = &subpass;
        rpCI.dependencyCount = 1;
        rpCI.pDependencies = &dep;
        VK_CHECK(vkCreateRenderPass(device, &rpCI, nullptr, &swap.renderPass));

        // ---- Framebuffers ----
        swap.fbs.resize(swImgCount);
        for (uint32_t i = 0; i < swImgCount; ++i) {
            VkImageView attsArr[] = { swap.views[i], swap.depthView };
            VkFramebufferCreateInfo fbCI{ VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO };
            fbCI.renderPass = swap.renderPass;
            fbCI.attachmentCount = 2;
            fbCI.pAttachments = attsArr;
            fbCI.width = swap.extent.width;
            fbCI.height = swap.extent.height;
            fbCI.layers = 1;
            VK_CHECK(vkCreateFramebuffer(device, &fbCI, nullptr, &swap.fbs[i]));
        }

        // ---- Pipeline layout (push constant: mat4) ----
        VkPushConstantRange pcRange{};
        pcRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
        pcRange.offset = 0;
        pcRange.size = sizeof(Mat4);

        VkPipelineLayoutCreateInfo plCI{ VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO };
        plCI.pushConstantRangeCount = 1;
        plCI.pPushConstantRanges = &pcRange;
        VK_CHECK(vkCreatePipelineLayout(device, &plCI, nullptr, &swap.pipelineLayout));

        // ---- Shaders ----
        VkShaderModule vertMod = create_shader(device, VERT_SPV, sizeof(VERT_SPV));
        VkShaderModule fragMod = create_shader(device, FRAG_SPV, sizeof(FRAG_SPV));

        VkPipelineShaderStageCreateInfo stages[2]{};
        stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
        stages[0].module = vertMod;
        stages[0].pName = "main";
        stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        stages[1].module = fragMod;
        stages[1].pName = "main";

        // Vertex input
        VkVertexInputBindingDescription bind{};
        bind.binding = 0;
        bind.stride = sizeof(Vertex);
        bind.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

        VkVertexInputAttributeDescription attrs[2]{};
        attrs[0].location = 0;
        attrs[0].binding = 0;
        attrs[0].format = VK_FORMAT_R32G32B32_SFLOAT;
        attrs[0].offset = offsetof(Vertex, pos);
        attrs[1].location = 1;
        attrs[1].binding = 0;
        attrs[1].format = VK_FORMAT_R32G32B32_SFLOAT;
        attrs[1].offset = offsetof(Vertex, col);

        VkPipelineVertexInputStateCreateInfo vis{
            VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
        vis.vertexBindingDescriptionCount = 1;
        vis.pVertexBindingDescriptions = &bind;
        vis.vertexAttributeDescriptionCount = 2;
        vis.pVertexAttributeDescriptions = attrs;

        VkPipelineInputAssemblyStateCreateInfo ias{
            VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO };
        ias.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

        VkViewport vp{ 0,0,(float)swap.extent.width,(float)swap.extent.height,0,1 };
        VkRect2D   sc{ {0,0},swap.extent };
        VkPipelineViewportStateCreateInfo vps{
            VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO };
        vps.viewportCount = 1; vps.pViewports = &vp;
        vps.scissorCount = 1; vps.pScissors = &sc;

        VkPipelineRasterizationStateCreateInfo rs{
            VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO };
        rs.polygonMode = VK_POLYGON_MODE_FILL;
        rs.cullMode = VK_CULL_MODE_BACK_BIT;
        rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        rs.lineWidth = 1.f;

        VkPipelineMultisampleStateCreateInfo ms{
            VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO };
        ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

        VkPipelineDepthStencilStateCreateInfo dss{
            VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO };
        dss.depthTestEnable = VK_TRUE;
        dss.depthWriteEnable = VK_TRUE;
        dss.depthCompareOp = VK_COMPARE_OP_LESS;

        VkPipelineColorBlendAttachmentState cba{};
        cba.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
            VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

        VkPipelineColorBlendStateCreateInfo cbs{
            VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO };
        cbs.attachmentCount = 1;
        cbs.pAttachments = &cba;

        VkGraphicsPipelineCreateInfo gpi{
            VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO };
        gpi.stageCount = 2;
        gpi.pStages = stages;
        gpi.pVertexInputState = &vis;
        gpi.pInputAssemblyState = &ias;
        gpi.pViewportState = &vps;
        gpi.pRasterizationState = &rs;
        gpi.pMultisampleState = &ms;
        gpi.pDepthStencilState = &dss;
        gpi.pColorBlendState = &cbs;
        gpi.layout = swap.pipelineLayout;
        gpi.renderPass = swap.renderPass;

        VK_CHECK(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &gpi,
            nullptr, &swap.pipeline));

        vkDestroyShaderModule(device, vertMod, nullptr);
        vkDestroyShaderModule(device, fragMod, nullptr);
    }
    
    
    std::vector<VkBuffer> vertexBuffers;
    std::vector<VkDeviceMemory> vertexMemory;
    VkBuffer   vBuf; VkDeviceMemory vMem;
    VkBuffer   iBuf; VkDeviceMemory iMem;
    VkDeviceMemory dMem;
    VkDeviceMemory nMem;
    VkDeviceMemory d2Mem;
    VkDeviceMemory n2Mem;
    VkBuffer   eBuf; VkBuffer   aBuf;
    VkBuffer   bBuf; VkBuffer   dBuf;
    VkBuffer   dBuf2; VkDeviceMemory d2Mem2;
    VkBuffer   aBuf2; VkDeviceMemory n2Mem2;
    VkBuffer       modelVBuf2; VkDeviceMemory modelVMem2;
    VkBuffer       modelIBuf2; VkDeviceMemory modelIMem2;
    VkBuffer       texVBuf; VkDeviceMemory texVMem;
    VkBuffer       texIBuf; VkDeviceMemory texIMem;
    VkBuffer       modelVBuf; VkDeviceMemory modelVMem;
    VkBuffer       modelIBuf; VkDeviceMemory modelIMem;
    VkBuffer       modelVBuf3; VkDeviceMemory modelVMem3;
    VkBuffer       modelIBuf3; VkDeviceMemory modelIMem3;
    VkBuffer texVBuf2; VkDeviceMemory texVMem2;
    VkBuffer texIBuf2; VkDeviceMemory texIMem2;
    uint32_t burgerIndexCount = 0;
    VkBuffer       objVBuf; VkDeviceMemory objVMem;
    VkBuffer       objIBuf; VkDeviceMemory objIMem;
    VkBuffer       objVBuf2; VkDeviceMemory objVMem2;
    VkBuffer       objIBuf2; VkDeviceMemory objIMem2;
    uint32_t       objIndexCount = 0;
    uint32_t       objIndexCount2 = 0;
    /*VkBuffer       texVBuf; VkDeviceMemory texVMem;
    VkBuffer       texIBuf; VkDeviceMemory texIMem;*/
    uint32_t modelIndexCount2 = 0;
    uint32_t modelIndexCount3 = 0;
    uint32_t modelIndexCount = 0;
    int PhysicalDevice(VkInstance instance) {
        uint32_t pdCount = 0;
        vkEnumeratePhysicalDevices(instance, &pdCount, nullptr);
        std::vector<VkPhysicalDevice> pds(pdCount);
        vkEnumeratePhysicalDevices(instance, &pdCount, pds.data());

        //VkPhysicalDevice physDev = VK_NULL_HANDLE;


        // Score each device, prefer discrete GPU
        int bestScore = -1;

        for (auto pd : pds) {
            uint32_t qfc = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(pd, &qfc, nullptr);
            std::vector<VkQueueFamilyProperties> qfps(qfc);
            vkGetPhysicalDeviceQueueFamilyProperties(pd, &qfc, qfps.data());

            std::optional<uint32_t> gf, pf;
            for (uint32_t i = 0; i < qfc; ++i) {
                if (qfps[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) gf = i;
                VkBool32 sup = VK_FALSE;
                vkGetPhysicalDeviceSurfaceSupportKHR(pd, i, surface, &sup);
                if (sup) pf = i;
                if (gf && pf) break;
            }
            if (!gf || !pf) continue; // not suitable

            VkPhysicalDeviceProperties props;
            vkGetPhysicalDeviceProperties(pd, &props);

            int score = 0;
            if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)   score = 3;
            if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) score = 2;
            if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU)    score = 1;

            //fprintf(stderr, "GPU [score=%d]: %s\n", score, props.deviceName);

            if (score > bestScore) {
                bestScore = score;
                physDev = pd;
                graphicsFamily = *gf;
                presentFamily = *pf;
            }
        }
        if (physDev == VK_NULL_HANDLE) {
            fprintf(stderr, "No suitable Vulkan device\n");
            return 1;
        }
        return 0;

    }
    struct Frame {
        VkCommandBuffer cb;
        VkSemaphore     imageAvail;
        VkSemaphore     renderDone;
        VkFence         inFlight;
    };
    std::array<Frame, FRAMES> frames{};
    VkInstance instance;
    VkQueue graphicsQueue, presentQueue;
    void extensions() {
        uint32_t extCount = 0;
        const char* const* sdlExts =
            SDL_Vulkan_GetInstanceExtensions(&extCount);

        VkApplicationInfo appInfo{ VK_STRUCTURE_TYPE_APPLICATION_INFO };
        appInfo.pApplicationName = "VkCube";
        appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
        appInfo.apiVersion = VK_API_VERSION_1_2;

        VkInstanceCreateInfo instCI{ VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO };
        instCI.pApplicationInfo = &appInfo;
        instCI.enabledExtensionCount = extCount;
        instCI.ppEnabledExtensionNames = sdlExts;


        VK_CHECK(vkCreateInstance(&instCI, nullptr, &instance));
    }
    void frameSync(VkCommandPool cmdPool) {
        

        VkCommandBufferAllocateInfo cbai{ VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };
        cbai.commandPool = cmdPool;
        cbai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        cbai.commandBufferCount = FRAMES;
        VkCommandBuffer cbs[FRAMES];
        VK_CHECK(vkAllocateCommandBuffers(device, &cbai, cbs));

        for (int i = 0; i < FRAMES; ++i) {
            frames[i].cb = cbs[i];
            VkSemaphoreCreateInfo si{ VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
            VkFenceCreateInfo     fi{ VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
                                     nullptr, VK_FENCE_CREATE_SIGNALED_BIT };
            VK_CHECK(vkCreateSemaphore(device, &si, nullptr, &frames[i].imageAvail));
            VK_CHECK(vkCreateSemaphore(device, &si, nullptr, &frames[i].renderDone));
            VK_CHECK(vkCreateFence(device, &fi, nullptr, &frames[i].inFlight));
        }
    }
    VkDescriptorPool imguiPool = VK_NULL_HANDLE;

    void initImGui(SDL_Window* window) {
        // Descriptor pool for ImGui
        VkDescriptorPoolSize poolSizes[] = {
        { VK_DESCRIPTOR_TYPE_SAMPLER, 1000 },
        { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1000 },
        { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1000 },
        { VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1000 },
        { VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER, 1000 },
        { VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER, 1000 },
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1000 },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1000 },
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1000 },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, 1000 },
        { VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 1000 }
        };

        VkDescriptorPoolCreateInfo dpCI{ VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO };
        dpCI.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
        dpCI.maxSets = 1000;
        dpCI.poolSizeCount = (uint32_t)std::size(poolSizes);
        dpCI.pPoolSizes = poolSizes;
        VK_CHECK(vkCreateDescriptorPool(device, &dpCI, nullptr, &imguiPool));

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        normalFont = io.Fonts->AddFontFromFileTTF("assets/arial.ttf", 18.0f);
        bigFont = io.Fonts->AddFontFromFileTTF("assets/arial.ttf", 48.0f);
        
        ImGui::StyleColorsDark();

        ImGui_ImplSDL3_InitForVulkan(window);

        ImGui_ImplVulkan_InitInfo initInfo{};
        initInfo.Instance = instance;
        initInfo.PhysicalDevice = physDev;
        initInfo.Device = device;
        initInfo.QueueFamily = graphicsFamily;
        initInfo.Queue = graphicsQueue;
        initInfo.DescriptorPool = imguiPool;
        initInfo.MinImageCount = 2;
        initInfo.ImageCount = (uint32_t)swap.views.size();
        initInfo.PipelineInfoMain.RenderPass = swap.renderPass; // <-- new location


        ImGui_ImplVulkan_Init(&initInfo);
    }

    void cleanupImGui() {
        ImGui_ImplVulkan_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
        vkDestroyDescriptorPool(device, imguiPool, nullptr);
    }
    void logicalDevice() {
        float qPriority = 1.f;
        std::vector<VkDeviceQueueCreateInfo> qcis;
        for (uint32_t qf : std::vector<uint32_t>{ graphicsFamily, presentFamily }) {
            bool already = false;
            for (auto& q : qcis) if (q.queueFamilyIndex == qf) { already = true; break; }
            if (!already) {
                VkDeviceQueueCreateInfo qi{ VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO };
                qi.queueFamilyIndex = qf;
                qi.queueCount = 1;
                qi.pQueuePriorities = &qPriority;
                qcis.push_back(qi);
            }
        }

        const char* devExt = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
        VkDeviceCreateInfo devCI{ VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO };
        devCI.queueCreateInfoCount = (uint32_t)qcis.size();
        devCI.pQueueCreateInfos = qcis.data();
        devCI.enabledExtensionCount = 1;
        devCI.ppEnabledExtensionNames = &devExt;

        VK_CHECK(vkCreateDevice(physDev, &devCI, nullptr, &device));


        vkGetDeviceQueue(device, graphicsFamily, 0, &graphicsQueue);
        vkGetDeviceQueue(device, presentFamily, 0, &presentQueue);
    }
    VkCommandPool cmdPool;
    void commandPool() {
        VkCommandPoolCreateInfo cpCI{ VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO };
        cpCI.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        cpCI.queueFamilyIndex = graphicsFamily;
        
        VK_CHECK(vkCreateCommandPool(device, &cpCI, nullptr, &cmdPool));
    }
    struct CubeGpuMesh {
        VkBuffer vertexBuffer = VK_NULL_HANDLE;
        VkDeviceMemory vertexMemory = VK_NULL_HANDLE;
        Vec3 color{};
    };
    void destroyCubeMesh(
        VkDevice device,
        CubeGpuMesh& mesh)
    {
        if (mesh.vertexBuffer != VK_NULL_HANDLE) {
            vkDestroyBuffer(device, mesh.vertexBuffer, nullptr);
            mesh.vertexBuffer = VK_NULL_HANDLE;
        }

        if (mesh.vertexMemory != VK_NULL_HANDLE) {
            vkFreeMemory(device, mesh.vertexMemory, nullptr);
            mesh.vertexMemory = VK_NULL_HANDLE;
        }
    }
    CubeGpuMesh createColoredCube(
        VkDevice device,
        VkPhysicalDevice physDev,
        VkCommandPool cmdPool,
        VkQueue graphicsQueue,
        Vec3 color)
    {
        // Generate vertices using your existing function.
        std::vector<Vertex> vertices = makeCubeVertices(color);

        CubeGpuMesh mesh{};
        mesh.color = color;

        VkDeviceSize bytes =
            vertices.size() * sizeof(Vertex);

        create_buffer(
            device, physDev, bytes,
            VK_BUFFER_USAGE_VERTEX_BUFFER_BIT |
            VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            mesh.vertexBuffer,
            mesh.vertexMemory
        );

        upload_buffer(
            device, physDev, cmdPool, graphicsQueue,
            mesh.vertexBuffer,
            vertices.data(),
            bytes
        );

        return mesh;
    }
    
	void vertexCreate(VkDevice device, VkPhysicalDevice physDev, VkCommandPool cmdPool, VkQueue graphicsQueue) {
        

        create_buffer(device, physDev, sizeof(VERTICES),
            VK_BUFFER_USAGE_VERTEX_BUFFER_BIT |
            VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            vBuf, vMem);
        upload_buffer(device, physDev, cmdPool, graphicsQueue,
            vBuf, VERTICES, sizeof(VERTICES));

        create_buffer(device, physDev, sizeof(INDICES),
            VK_BUFFER_USAGE_INDEX_BUFFER_BIT |
            VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            iBuf, iMem);
        upload_buffer(device, physDev, cmdPool, graphicsQueue,
            iBuf, INDICES, sizeof(INDICES));
        create_buffer(device, physDev, sizeof(VERTICES2),
            VK_BUFFER_USAGE_VERTEX_BUFFER_BIT |
            VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            eBuf, nMem);
        upload_buffer(device, physDev, cmdPool, graphicsQueue,
            eBuf, VERTICES2, sizeof(VERTICES2));

        create_buffer(device, physDev, sizeof(INDICES),
            VK_BUFFER_USAGE_INDEX_BUFFER_BIT |
            VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            bBuf, dMem);
        upload_buffer(device, physDev, cmdPool, graphicsQueue,
            bBuf, INDICES, sizeof(INDICES));
        create_buffer(device, physDev, sizeof(VERTICES3),
            VK_BUFFER_USAGE_VERTEX_BUFFER_BIT |
            VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            aBuf, d2Mem);
        upload_buffer(device, physDev, cmdPool, graphicsQueue,
            aBuf, VERTICES3, sizeof(VERTICES3));

        create_buffer(device, physDev, sizeof(INDICES),
            VK_BUFFER_USAGE_INDEX_BUFFER_BIT |
            VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            dBuf, n2Mem);
        upload_buffer(device, physDev, cmdPool, graphicsQueue,
            dBuf, INDICES, sizeof(INDICES));
        create_buffer(device, physDev, sizeof(VERTICES4),
            VK_BUFFER_USAGE_VERTEX_BUFFER_BIT |
            VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            aBuf2, d2Mem2);
        upload_buffer(device, physDev, cmdPool, graphicsQueue,
            aBuf2, VERTICES4, sizeof(VERTICES4));

        create_buffer(device, physDev, sizeof(INDICES),
            VK_BUFFER_USAGE_INDEX_BUFFER_BIT |
            VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            dBuf2, n2Mem2);
        upload_buffer(device, physDev, cmdPool, graphicsQueue,
            dBuf2, INDICES, sizeof(INDICES));
        
        create_buffer(device, physDev, sizeof(TEX_VERTS),
            VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, texVBuf, texVMem);
        upload_buffer(device, physDev, cmdPool, graphicsQueue,
            texVBuf, TEX_VERTS, sizeof(TEX_VERTS));

        create_buffer(device, physDev, sizeof(INDICES),
            VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, texIBuf, texIMem);
        upload_buffer(device, physDev, cmdPool, graphicsQueue,
            texIBuf, INDICES, sizeof(INDICES));   // reuse same index pattern
        vertexBuffers.push_back(vBuf);
        vertexBuffers.push_back(eBuf);
        vertexBuffers.push_back(aBuf);
        vertexBuffers.push_back(bBuf);
        vertexBuffers.push_back(dBuf);
        vertexBuffers.push_back(aBuf2);
        vertexBuffers.push_back(dBuf2);
        vertexBuffers.push_back(iBuf);
        vertexMemory.push_back(vMem);
        vertexMemory.push_back(iMem);
        vertexMemory.push_back(nMem);
        vertexMemory.push_back(dMem);
        vertexMemory.push_back(n2Mem);
        vertexMemory.push_back(d2Mem);
        vertexMemory.push_back(n2Mem2);
        vertexMemory.push_back(d2Mem2);
		vertexMemory.push_back(texVMem);
		vertexMemory.push_back(texIMem);
        vertexBuffers.push_back(texVBuf);
        vertexBuffers.push_back(texIBuf);

        

        MeshData mesh = load_obj("assets/sphere.obj", 1.f, 0.757f, 0.027f, false);
        create_buffer(device, physDev,
            mesh.vertices.size() * sizeof(Vertex),
            VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            modelVBuf, modelVMem);
        upload_buffer(device, physDev, cmdPool, graphicsQueue,
            modelVBuf, mesh.vertices.data(),
            mesh.vertices.size() * sizeof(Vertex));

        create_buffer(device, physDev,
            mesh.indices.size() * sizeof(uint16_t),
            VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            modelIBuf, modelIMem);
        upload_buffer(device, physDev, cmdPool, graphicsQueue,
            modelIBuf, mesh.indices.data(),
            mesh.indices.size() * sizeof(uint16_t));
        vertexBuffers.push_back(modelVBuf);
        vertexBuffers.push_back(modelIBuf);
        vertexMemory.push_back(modelVMem);
        vertexMemory.push_back(modelIMem);
        modelIndexCount = (uint32_t)mesh.indices.size();
        MeshData mesh2 = load_obj("assets/gun.obj", 0.5f, 1.0f, 0.5f, true);
        


        create_buffer(device, physDev,
            mesh2.vertices.size() * sizeof(Vertex),
            VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            modelVBuf2, modelVMem2);
        upload_buffer(device, physDev, cmdPool, graphicsQueue,
            modelVBuf2, mesh2.vertices.data(),
            mesh2.vertices.size() * sizeof(Vertex));

        create_buffer(device, physDev,
            mesh2.indices.size() * sizeof(uint16_t),
            VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            modelIBuf2, modelIMem2);
        upload_buffer(device, physDev, cmdPool, graphicsQueue,
            modelIBuf2, mesh2.indices.data(),
            mesh2.indices.size() * sizeof(uint16_t));
        vertexBuffers.push_back(modelVBuf2);
        vertexBuffers.push_back(modelIBuf2);
        vertexMemory.push_back(modelVMem2);
        vertexMemory.push_back(modelIMem2);
        modelIndexCount2 = (uint32_t)mesh2.indices.size();
        MeshData mesh3 = load_obj("assets/Tree1.obj", 0.5f, 1.0f, 0.5f, false);



        create_buffer(device, physDev,
            mesh3.vertices.size() * sizeof(Vertex),
            VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            modelVBuf3, modelVMem3);
        upload_buffer(device, physDev, cmdPool, graphicsQueue,
            modelVBuf3, mesh3.vertices.data(),
            mesh3.vertices.size() * sizeof(Vertex));

        create_buffer(device, physDev,
            mesh3.indices.size() * sizeof(uint16_t),
            VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            modelIBuf3, modelIMem3);
        upload_buffer(device, physDev, cmdPool, graphicsQueue,
            modelIBuf3, mesh3.indices.data(),
            mesh3.indices.size() * sizeof(uint16_t));
        vertexBuffers.push_back(modelVBuf3);
        vertexBuffers.push_back(modelIBuf3);
        vertexMemory.push_back(modelVMem3);
        vertexMemory.push_back(modelIMem3);
        modelIndexCount3 = (uint32_t)mesh3.indices.size();
        TexMeshData burgerMesh = load_gltf_textured("assets/ak47.gltf");

        create_buffer(device, physDev,
            burgerMesh.vertices.size() * sizeof(TexVertex),
            VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            texVBuf2, texVMem2);
        upload_buffer(device, physDev, cmdPool, graphicsQueue,
            texVBuf2, burgerMesh.vertices.data(), burgerMesh.vertices.size() * sizeof(TexVertex));

        create_buffer(device, physDev,
            burgerMesh.indices.size() * sizeof(uint16_t),
            VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            texIBuf2, texIMem2);
        upload_buffer(device, physDev, cmdPool, graphicsQueue,
            texIBuf2, burgerMesh.indices.data(), burgerMesh.indices.size() * sizeof(uint16_t));

        vertexBuffers.push_back(texVBuf2);
        vertexBuffers.push_back(texIBuf2);
        vertexMemory.push_back(texVMem2);
        vertexMemory.push_back(texIMem2);
        burgerIndexCount = (uint32_t)burgerMesh.indices.size();
        ObjTexMeshData objMesh = load_obj_textured("assets/Ladder.obj");

        create_buffer(device, physDev,
            objMesh.mesh.vertices.size() * sizeof(TexVertex),
            VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            objVBuf, objVMem);
        upload_buffer(device, physDev, cmdPool, graphicsQueue,
            objVBuf, objMesh.mesh.vertices.data(),
            objMesh.mesh.vertices.size() * sizeof(TexVertex));

        create_buffer(device, physDev,
            objMesh.mesh.indices.size() * sizeof(uint16_t),
            VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            objIBuf, objIMem);
        upload_buffer(device, physDev, cmdPool, graphicsQueue,
            objIBuf, objMesh.mesh.indices.data(),
            objMesh.mesh.indices.size() * sizeof(uint16_t));

        vertexBuffers.push_back(objVBuf);
        vertexBuffers.push_back(objIBuf);
        vertexMemory.push_back(objVMem);
        vertexMemory.push_back(objIMem);
        objIndexCount = (uint32_t)objMesh.mesh.indices.size();
        ObjTexMeshData objMesh2 = load_obj_textured("assets/Grass_Block.obj");

        create_buffer(device, physDev,
            objMesh2.mesh.vertices.size() * sizeof(TexVertex),
            VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            objVBuf2, objVMem2);
        upload_buffer(device, physDev, cmdPool, graphicsQueue,
            objVBuf2, objMesh2.mesh.vertices.data(),
            objMesh2.mesh.vertices.size() * sizeof(TexVertex));

        create_buffer(device, physDev,
            objMesh2.mesh.indices.size() * sizeof(uint16_t),
            VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            objIBuf2, objIMem2);
        upload_buffer(device, physDev, cmdPool, graphicsQueue,
            objIBuf2, objMesh2.mesh.indices.data(),
            objMesh2.mesh.indices.size() * sizeof(uint16_t));

        vertexBuffers.push_back(objVBuf2);
        vertexBuffers.push_back(objIBuf2);
        vertexMemory.push_back(objVMem2);
        vertexMemory.push_back(objIMem2);
        objIndexCount2 = (uint32_t)objMesh2.mesh.indices.size();

        
	}
    void createDefaultConfig()
    {
        // Create the assets directory if it doesn't exist
        fs::create_directories("assets");

        // Create config.txt with default values
        std::ofstream file(configPath);

        if (!file.is_open())
        {
            std::cerr << "Failed to create config.txt\n";
            return;
        }

        file << "fov:90\nmusic:1";

        file.close();

        std::cout << "Created default config.txt\n";
    }

    void ensureConfigExists()
    {
        if (!fs::exists(configPath))
        {
            std::cout << "config.txt is missing. Creating it...\n";
            createDefaultConfig();
        }
    }
    float GetMusic() {
        ensureConfigExists();
        std::ifstream file(configPath);

        if (!file.is_open())
        {
            std::cerr << "Failed to open config.txt\n";
            return 90.f;
        }
        std::string line;
        std::string key;
        float music;
        bool foundMusic = false;

        // Reads: fov:120
        while (std::getline(file, line))
        {
            // Look for the exact keyword "fov:"
            if (line.rfind("music:", 0) == 0)
            {
                foundMusic = true;

                std::string value = line.substr(6);

                try
                {
                    if (std::stof(value) > 0) {
                        music = 1.0f;
                    }
                    else {
						music = 0.0f;
                    }
                }
                catch (...)
                {
                    std::cerr << "Music value doesn't contain a valid number. "
                        << "Using default 1.\n";
                    music = 1.0f;
                }
            }
        }

        std::cout << "MUSIC: " << music << '\n';

        return static_cast<float>(music);
    }
    float GetFov() {
		ensureConfigExists();
        std::ifstream file(configPath);

        if (!file.is_open())
        {
            std::cerr << "Failed to open config.txt\n";
            return 90.f;
        }
        std::string line;
        std::string key;
        float fov;
        bool foundFov = false;
        

        // Reads: fov:120
        while (std::getline(file, line))
        {
            // Look for the exact keyword "fov:"
            if (line.rfind("fov:", 0) == 0)
            {
                foundFov = true;

                std::string value = line.substr(4);

                try
                {
                    fov = std::stof(value);
                }
                catch (...)
                {
                    std::cerr << "FOV value doesn't contain a valid number. "
                        << "Using default 90.\n";
                    return 90.0f;
                }

                break;
            }
        }
        if (!foundFov)
        {
            std::cerr << "Could not find 'fov:' in config.txt. "
                << "Using default 90.\n";
            return 90.0f;
        }
        if(fov > 120) {
            std::cerr << "FOV value out of range (40-120). Using max 120.\n";
            fov = 120;
		}
        else if (fov < 40 && fov > 0) {
            std::cerr << "FOV value out of range (40-120). Using minimum 40.\n";
            fov = 40;
		}
        else if(fov <= 0) {
            std::cerr << "FOV value doesnt contain a valid number. Using default 90.\n";
			fov = 90;
        }

        std::cout << "FOV: " << fov << '\n';

        return static_cast<float>(fov);
    }
    inline bool initialization(InitData& out) {
        // extensions() ve surface oluþturma + cihaz/komut havuzu/vertex oluþturma
        extensions();

        if (!SDL_Vulkan_CreateSurface(window, instance, nullptr, &surface)) {
            fprintf(stderr, "SDL_Vulkan_CreateSurface: %s\n", SDL_GetError());
            return false;
        }

        PhysicalDevice(instance);
        logicalDevice();
        commandPool();

        vertexCreate(device, physDev, cmdPool, graphicsQueue);

        out.destroySwap = [&]() {
            destroySwapCall(device);
            };

        out.woodTex = load_texture(device, physDev, cmdPool, graphicsQueue, "assets/box.png");
        out.woodDesc = create_tex_descriptors(device, out.woodTex);
        out.myObjTex3 = load_texture(device, physDev, cmdPool, graphicsQueue, "assets/tnt.png");
        out.myObjDesc3 = create_tex_descriptors(device, out.myObjTex3);
        out.burgerTex = load_texture(device, physDev, cmdPool, graphicsQueue, "assets/textures/material_baseColor.png");
        out.burgerDesc = create_tex_descriptors(device, out.burgerTex);

        out.myObj = load_obj_textured("assets/Ladder.obj");
        out.myObjTex = out.myObj.diffuseTexPath.empty()
            ? out.woodTex
            : load_texture(device, physDev, cmdPool, graphicsQueue, out.myObj.diffuseTexPath.c_str());
        out.myObjDesc = create_tex_descriptors(device, out.myObjTex);

        out.myObj2 = load_obj_textured("assets/Grass_Block.obj");
        out.myObjTex2 = out.myObj2.diffuseTexPath.empty()
            ? out.woodTex
            : load_texture(device, physDev, cmdPool, graphicsQueue, out.myObj2.diffuseTexPath.c_str());
        out.myObjDesc2 = create_tex_descriptors(device, out.myObjTex2);

        out.buildSwap = [&](VkSwapchainKHR old) {
            callBuildSwap(device, physDev, surface, swap, graphicsFamily, presentFamily, old);

            if (out.texPipe.pipeline) destroy_tex_pipeline(device, out.texPipe);
            out.texPipe = build_tex_pipeline(device, swap.renderPass, swap.extent, out.woodDesc.layout);

            if (out.burgerPipe.pipeline) destroy_tex_pipeline(device, out.burgerPipe);
            out.burgerPipe = build_tex_pipeline(device, swap.renderPass, swap.extent, out.burgerDesc.layout);

            if (out.myObjPipe.pipeline) destroy_tex_pipeline(device, out.myObjPipe);
            out.myObjPipe = build_tex_pipeline(device, swap.renderPass, swap.extent, out.myObjDesc.layout);

            if (out.myObjPipe2.pipeline) destroy_tex_pipeline(device, out.myObjPipe2);
            out.myObjPipe2 = build_tex_pipeline(device, swap.renderPass, swap.extent, out.myObjDesc2.layout);

            if (out.myObjPipe3.pipeline) destroy_tex_pipeline(device, out.myObjPipe3);
            out.myObjPipe3 = build_tex_pipeline(device, swap.renderPass, swap.extent, out.myObjDesc3.layout);
            };

        out.buildSwap(VK_NULL_HANDLE);

        frameSync(cmdPool);
        initImGui(window);

        return true;
    }
    
    void Submit(Frame& f, uint32_t imgIdx) {
        // Submit
        VkPipelineStageFlags wait = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        VkSubmitInfo si{ VK_STRUCTURE_TYPE_SUBMIT_INFO };
        si.waitSemaphoreCount = 1;
        si.pWaitSemaphores = &f.imageAvail;
        si.pWaitDstStageMask = &wait;
        si.commandBufferCount = 1;
        si.pCommandBuffers = &f.cb;
        si.signalSemaphoreCount = 1;
        si.pSignalSemaphores = &f.renderDone;
        VK_CHECK(vkQueueSubmit(graphicsQueue, 1, &si, f.inFlight));

        // Present
        VkPresentInfoKHR pi{ VK_STRUCTURE_TYPE_PRESENT_INFO_KHR };
        pi.waitSemaphoreCount = 1;
        pi.pWaitSemaphores = &f.renderDone;
        pi.swapchainCount = 1;
        pi.pSwapchains = &swap.swapchain;
        pi.pImageIndices = &imgIdx;
        vkQueuePresentKHR(presentQueue, &pi);
    }
    void cleanup(VkDevice device) {
        for (size_t i = 0; i < vertexBuffers.size(); i++) {
            std::cout << "Destroying vertex buffer " << i << std::endl;
            vkDestroyBuffer(device, vertexBuffers[i], nullptr);
            vkFreeMemory(device, vertexMemory[i], nullptr);
        }
	}
    void internalCleanup(VkDevice device, VkCommandPool cmdPool, VkInstance instance, VkSurfaceKHR surface) {
        vkDestroyCommandPool(device, cmdPool, nullptr);
        vkDestroyDevice(device, nullptr);
        vkDestroySurfaceKHR(instance, surface, nullptr);
        vkDestroyInstance(instance, nullptr);
        SDL_DestroyWindow(window);
        SDL_Quit();
	}
    void waitIdle(VkDevice device) {
        vkDeviceWaitIdle(device);
	}
    
    
}
