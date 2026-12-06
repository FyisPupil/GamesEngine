#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#include <vulkan/vulkan.h>
#include <glm/glm.hpp>
#include <iostream>
#include <stdexcept>
#include <cstdlib>
#include <vector>
#include <cstring>
#include <optional>
#include <set>
#include <fstream>
#include <algorithm> // 用于 std::max 和 std::min
#include <array>

const uint32_t WIDTH = 800;
const uint32_t HEIGHT = 600;

#ifndef SHADER_OUTPUT_DIR
#define SHADER_OUTPUT_DIR "shaders"
#endif

const std::vector<const char*> validationLayers = {
    "VK_LAYER_KHRONOS_validation"
};

#ifdef NDEBUG
const bool enableValidationLayers = false;
#else
const bool enableValidationLayers = true;
#endif
// ============ 顶点数据 ============
struct Vertex {
    glm::vec2 pos;
    glm::vec3 color;
};
const std::vector<Vertex> vertices = {
    {{0.0f, -0.5f}, {1.0f, 0.0f, 0.0f}},
    {{0.5f, 0.5f}, {0.0f, 1.0f, 0.0f}},
    {{-0.5f, 0.5f}, {0.0f, 0.0f, 1.0f}}
};
VkResult CreateDebugUtilsMessengerEXT(VkInstance instance, const VkDebugUtilsMessengerCreateInfoEXT* pCreateInfo, const VkAllocationCallbacks* pAllocator, VkDebugUtilsMessengerEXT* pDebugMessenger) {
    auto func = (PFN_vkCreateDebugUtilsMessengerEXT) vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT");
    if (func != nullptr) {
        return func(instance, pCreateInfo, pAllocator, pDebugMessenger);
    } else {
        return VK_ERROR_EXTENSION_NOT_PRESENT;
    }
}
void DestroyDebugUtilsMessengerEXT(VkInstance instance, VkDebugUtilsMessengerEXT debugMessenger, const VkAllocationCallbacks* pAllocator) {
    auto func = (PFN_vkDestroyDebugUtilsMessengerEXT) vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT");
    if (func != nullptr) {
        func(instance, debugMessenger, pAllocator);
    }
}
class HelloTriangleApplication {
public:
    void run() {
        initWindow();
        initVulkan();
        mainLoop();
        cleanup();
    }

private:
    GLFWwindow* window;
    VkInstance instance;
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VkDevice device;// 逻辑设备
    VkDebugUtilsMessengerEXT debugMessenger;
    VkQueue graphicsQueue;
    VkSurfaceKHR surface;
    VkQueue presentQueue;
    VkSwapchainKHR swapChain;
    std::vector<VkImage> swapChainImages;
    VkFormat swapChainImageFormat;
    VkExtent2D swapChainExtent;
    std::vector<VkImageView> swapChainImageViews;
    VkRenderPass renderPass;
    VkPipelineLayout pipelineLayout;
    VkPipeline graphicsPipeline;
    std::vector<VkFramebuffer> swapChainFramebuffers;
    VkCommandPool commandPool;
    std::vector<VkCommandBuffer> commandBuffers;
    std::vector<VkSemaphore> imageAvailableSemaphores;
    std::vector<VkSemaphore> renderFinishedSemaphores;
    std::vector<VkFence> inFlightFences;
    size_t currentFrame = 0;
    const int MAX_FRAMES_IN_FLIGHT = 2;
    VkBuffer vertexBuffer;
    VkDeviceMemory vertexBufferMemory;

    // ---------- 窗口 ----------
    void initWindow() {
        glfwInit();
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
        window = glfwCreateWindow(WIDTH, HEIGHT, "Vulkan Triangle", nullptr, nullptr);
    }

    // ---------- 初始化 ----------
    void initVulkan() {
        createInstance();
       
        createSurface();
        pickPhysicalDevice();
        createLogicalDevice();
        createSwapChain();
        createImageViews();
        createRenderPass();
        createGraphicsPipeline();
        createFramebuffers();
        createCommandPool();
        createVertexBuffer();
        createCommandBuffers();
        createSyncObjects();
    }

    void createInstance() {
        VkApplicationInfo appInfo{};
        appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        appInfo.pApplicationName = "Triangle";
        appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
        appInfo.pEngineName = "No Engine";
        appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
        appInfo.apiVersion = VK_API_VERSION_1_0;

        uint32_t glfwExtensionCount = 0;
        const char** glfwExtensions =
            glfwGetRequiredInstanceExtensions(&glfwExtensionCount);
        std::vector<const char*> extensions(glfwExtensions, glfwExtensions + glfwExtensionCount);
        if (enableValidationLayers) {
            extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        }
        VkInstanceCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        createInfo.pApplicationInfo = &appInfo;
        createInfo.enabledExtensionCount   = (uint32_t)extensions.size();
        createInfo.ppEnabledExtensionNames = extensions.data();

        VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo{};
        if (enableValidationLayers) {
            createInfo.enabledLayerCount = (uint32_t)validationLayers.size();
            createInfo.ppEnabledLayerNames = validationLayers.data();
            populateDebugMessengerCreateInfo(debugCreateInfo);
            createInfo.pNext = &debugCreateInfo;
        }
        if (vkCreateInstance(&createInfo, nullptr, &instance) != VK_SUCCESS)
            throw std::runtime_error("failed to create instance!");
        setupDebugMessenger();
    }

    static VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
        VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
        VkDebugUtilsMessageTypeFlagsEXT messageType,
        const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
        void* pUserData)
    {
        std::cerr << "validation layer: " << pCallbackData->pMessage << std::endl;
        return VK_FALSE;
    }
    
    void populateDebugMessengerCreateInfo(VkDebugUtilsMessengerCreateInfoEXT& createInfo) {
            createInfo = {};
            createInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
            createInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
            createInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
            createInfo.pfnUserCallback = debugCallback;
        }

    void setupDebugMessenger() {
        if (!enableValidationLayers) return;

        VkDebugUtilsMessengerCreateInfoEXT createInfo;
        populateDebugMessengerCreateInfo(createInfo);

        if (CreateDebugUtilsMessengerEXT(instance, &createInfo, nullptr, &debugMessenger) != VK_SUCCESS) {
            throw std::runtime_error("failed to set up debug messenger!");
        }
    }

    void createSurface() {
        if (glfwCreateWindowSurface(instance, window, nullptr, &surface) != VK_SUCCESS)
            throw std::runtime_error("failed to create window surface!");
    }

    // ---------- 设备 ----------
    struct QueueFamilyIndices {
        std::optional<uint32_t> graphicsFamily;
        std::optional<uint32_t> presentFamily;
        bool isComplete() const { return graphicsFamily.has_value() && presentFamily.has_value(); }
    };

    QueueFamilyIndices findQueueFamilies(VkPhysicalDevice dev) {
        QueueFamilyIndices indices;
        uint32_t count = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(dev, &count, nullptr);
        std::vector<VkQueueFamilyProperties> families(count);
        vkGetPhysicalDeviceQueueFamilyProperties(dev, &count, families.data());

        for (uint32_t i = 0; i < count; ++i) {
            //VK_QUEUE_GRAPHICS_BIT	提交绘制命令
            if (families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)
                indices.graphicsFamily = i;
            VkBool32 presentSupport = false;
            vkGetPhysicalDeviceSurfaceSupportKHR(dev, i, surface, &presentSupport);
            if (presentSupport) indices.presentFamily = i;//② 这个族能往 surface 显示 → 记下索引 i
            if (indices.isComplete()) break;
        }
        return indices;
    }
    /*
    *队列族（Queue Family） 是 GPU 上执行命令的"通道组"。一个 GPU 通常有多个队列族，比如：
    *0 号：支持图形（GRAPHICS）、计算、传输
    *1 号：只支持传输（专门做内存拷贝）
    *2 号：只支持计算
    */
    void pickPhysicalDevice() {
        uint32_t count = 0;
        vkEnumeratePhysicalDevices(instance, &count, nullptr);
        if (count == 0) throw std::runtime_error("no Vulkan GPU found");
        std::vector<VkPhysicalDevice> devices(count);
        vkEnumeratePhysicalDevices(instance, &count, devices.data());
        for (auto d : devices) {
            if (findQueueFamilies(d).isComplete()) {
                physicalDevice = d;
                break;
            }
        }
        if (physicalDevice == VK_NULL_HANDLE)
            throw std::runtime_error("no suitable GPU");
    }

void createLogicalDevice() {
    // ---------------------------------------------------------------
    // 第 1 步：重新查一次这块 GPU 的队列族编号
    // 为什么又查一遍？因为 pickPhysicalDevice() 里查的结果没存下来，
    // 这里需要知道 graphicsFamily / presentFamily 的具体索引值，
    // 才能告诉 vkCreateDevice "我要用哪几个队列族"。
    // ---------------------------------------------------------------
    QueueFamilyIndices indices = findQueueFamilies(physicalDevice);

    // queueCreateInfos 是"我要创建哪些队列"的清单。
    // 每个 VkDeviceQueueCreateInfo 描述一个队列族 + 要几个队列。
    std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;

    // ---------------------------------------------------------------
    // 第 2 步：去重
    // graphicsFamily 和 presentFamily 可能是同一个编号（大多数桌面 GPU 如此），
    // 也可能是两个不同编号。如果相同，只应该创建一次队列，
    // 否则 vkCreateDevice 会因为重复的 queueFamilyIndex 报错。
    // std::set 自动去重 + 排序，正好干这个。
    // ---------------------------------------------------------------
    std::set<uint32_t> uniqueFamilies = {
        indices.graphicsFamily.value(),   // .value() 把 optional 里的值取出来
        indices.presentFamily.value()
    };

    // 队列优先级：范围 [0.0, 1.0]，1.0 最高。
    // 只有一个队列时这个值无所谓，多个队列竞争时才影响调度。
    // 注意：pQueuePriorities 要求指针在 vkCreateDevice 调用期间有效，
    // 所以 priority 必须是活得够久的变量（不能是临时量/局部于循环块）。
    float priority = 1.0f;

    for (uint32_t family : uniqueFamilies) {
        // 为每个"唯一的队列族"填一份描述
        VkDeviceQueueCreateInfo q{};
        q.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        q.queueFamilyIndex = family;      // 队列族编号（来自上面的 set）
        q.queueCount = 1;                 // 这个族里我要 1 个队列
        q.pQueuePriorities = &priority;   // 优先级数组，长度必须 = queueCount
        queueCreateInfos.push_back(q);
    }

    // ---------------------------------------------------------------
    // 第 3 步：设备特性开关
    // VkPhysicalDeviceFeatures 是一堆 bool，比如：
    //   .geometryShader、.tessellationShader、.fillModeNonSolid ...
    // 全 {} 初始化 = 所有特性都关闭。
    // 入门阶段（画三角形）用不到任何高级特性，所以全关。
    // 将来要用几何着色器时，这里要相应打开。
    // ---------------------------------------------------------------
    VkPhysicalDeviceFeatures features{};

    // ---------------------------------------------------------------
    // 第 4 步：设备扩展
    // 设备级扩展（区别于 instance 级扩展）。
    // 画到窗口必须启用 VK_KHR_swapchain，这是 Vulkan 规范强制的：
    // 不加它，创建出来的设备没法使用交换链。
    // 将来加 Ray Tracing / 动态渲染等还要往这里加。
    // ---------------------------------------------------------------
    const std::vector<const char*> deviceExtensions = {
        VK_KHR_SWAPCHAIN_EXTENSION_NAME
    };

    // ---------------------------------------------------------------
    // 第 5 步：组装 VkDeviceCreateInfo
    // ---------------------------------------------------------------
    VkDeviceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;

    // 队列配置：数量和指针必须配套（跟之前 instance 扩展那套一样）
    createInfo.queueCreateInfoCount = (uint32_t)queueCreateInfos.size();
    createInfo.pQueueCreateInfos    = queueCreateInfos.data();

    // 特性（全关）
    createInfo.pEnabledFeatures = &features;

    // 设备扩展：数量和指针同样必须配套
    createInfo.enabledExtensionCount   = (uint32_t)deviceExtensions.size();
    createInfo.ppEnabledExtensionNames = deviceExtensions.data();

    // 注意：createInfo 里没有 enabledLayerCount / ppEnabledLayerNames。
    // 在较新的 Vulkan 里，设备层（device layers）已废弃，
    // 验证层只需在 instance 创建时启用即可，这里不需要重复。
    // （老教程会写 device 层，但现在写了也会被忽略。）

    // ---------------------------------------------------------------
    // 第 6 步：真正创建设备
    // 第一个参数 physicalDevice：基于哪块物理 GPU 创建
    // 返回值 device：逻辑设备句柄（后续所有 vkCmd*、vkCreate* 都用它）
    // ---------------------------------------------------------------
    if (vkCreateDevice(physicalDevice, &createInfo, nullptr, &device) != VK_SUCCESS)
        throw std::runtime_error("failed to create logical device");

    // ---------------------------------------------------------------
    // 第 7 步：取队列句柄
    // 创建设备时"申请"了队列族，但具体队列对象要通过 vkGetDeviceQueue 拿。
    // 参数含义：device、队列族编号、该族里的队列索引（0 表示第一个）、
    //          输出到 graphicsQueue / presentQueue。
    //
    // 如果 graphicsFamily == presentFamily，这两次调用拿到的其实是
    // 同一个 VkQueue（同一个族的同一个索引 0）。
    // 如果不同，则拿到两个不同的队列。
    // ---------------------------------------------------------------
    vkGetDeviceQueue(device, indices.graphicsFamily.value(), 0, &graphicsQueue);
    vkGetDeviceQueue(device, indices.presentFamily.value(), 0, &presentQueue);
}
    // ---------- 交换链 ----------
    struct SwapChainSupportDetails {
        VkSurfaceCapabilitiesKHR capabilities;// 交换链能力
        std::vector<VkSurfaceFormatKHR> formats;// 交换链支持的像素格式
        std::vector<VkPresentModeKHR> presentModes;// 交换链支持的显示模式
    };

SwapChainSupportDetails querySwapChainSupport(VkPhysicalDevice dev) {
    SwapChainSupportDetails details;

    // ---------------------------------------------------------------
    // ① 查询"表面能力"
    // 这是三者中唯一不需要"查两次"的：Vulkan 直接填一个结构体回来。
    // 里面包含：
    //   minImageCount / maxImageCount  —— 交换链最少/最多几张图
    //   currentExtent                  —— 当前窗口实际像素尺寸
    //   minImageExtent / maxImageExtent —— 允许的图像尺寸范围
    //   supportedTransforms            —— 支持哪些旋转/翻转
    //   currentTransform               —— 当前应用着的变换
    //   supportedCompositeAlpha        —— 支持的合成 alpha 模式
    //   supportedUsageFlags            —— 图像能用作什么（颜色附件等）
    // ---------------------------------------------------------------
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(dev, surface, &details.capabilities);

    // ---------------------------------------------------------------
    // ② 查询"支持的表面格式"——经典"查两次"模式
    // 第一次：只查数量（指针传 nullptr）
    // ---------------------------------------------------------------
    uint32_t formatCount;
    vkGetPhysicalDeviceSurfaceFormatsKHR(dev, surface, &formatCount, nullptr);

    // 只有数量 > 0 才去分配 + 第二次查询。
    // 某些情况下 formatCount 可能为 0（表面不支持任何格式），
    // 此时 resize(0) 再调第二次是无意义的，所以加个 if 保护。
    if (formatCount) {
        details.formats.resize(formatCount);          // 按数量分配 vector
        // 第二次：真正填数据
        vkGetPhysicalDeviceSurfaceFormatsKHR(dev, surface, &formatCount, details.formats.data());
        // 注意：第二次调用时 formatCount 既是输入也是输出。
        // 规范允许它在两次调用之间变化（理论上极少发生），
        // 所以这里把 &formatCount 又传进去，Vulkan 会把实际写入的数量回填。
    }

    // ---------------------------------------------------------------
    // ③ 查询"支持的呈现模式"——同样是"查两次"模式
    // 呈现模式决定"什么时候把画好的图显示到屏幕"：
    //   VK_PRESENT_MODE_IMMEDIATE_KHR  —— 立刻显示，可能撕裂
    //   VK_PRESENT_MODE_FIFO_KHR       —— 队列 + 垂直同步（一定支持，规范保证）
    //   VK_PRESENT_MODE_MAILBOX_KHR    —— 三缓冲，低延迟（不一定支持）
    //   VK_PRESENT_MODE_FIFO_RELAXED_KHR —— FIFO 变体，撕裂换低延迟
    // ---------------------------------------------------------------
    uint32_t presentModeCount;
    vkGetPhysicalDeviceSurfacePresentModesKHR(dev, surface, &presentModeCount, nullptr);
    if (presentModeCount) {
        details.presentModes.resize(presentModeCount);
        vkGetPhysicalDeviceSurfacePresentModesKHR(dev, surface, &presentModeCount, details.presentModes.data());
    }

    return details;
}

    VkSurfaceFormatKHR chooseSwapSurfaceFormat(const std::vector<VkSurfaceFormatKHR>& formats) {
        for (const auto& f : formats)
            if (f.format == VK_FORMAT_B8G8R8A8_SRGB &&
                f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
                return f;
        return formats[0];
    }

    VkPresentModeKHR chooseSwapPresentMode(const std::vector<VkPresentModeKHR>& modes) {
        for (auto m : modes)
            if (m == VK_PRESENT_MODE_MAILBOX_KHR) return m;
        return VK_PRESENT_MODE_FIFO_KHR;
    }

    VkExtent2D chooseSwapExtent(const VkSurfaceCapabilitiesKHR& caps) {
        if (caps.currentExtent.width != UINT32_MAX) return caps.currentExtent;
        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        VkExtent2D extent = { (uint32_t)w, (uint32_t)h };
        extent.width = std::max(caps.minImageExtent.width, std::min(caps.maxImageExtent.width, extent.width));
        extent.height = std::max(caps.minImageExtent.height, std::min(caps.maxImageExtent.height, extent.height));
        return extent;
    }

   void createSwapChain() {
    // ---------------------------------------------------------------
    // ① 收集这块 GPU 对当前 surface 的支持详情
    // （就是上一段 querySwapChainSupport 的返回）
    // ---------------------------------------------------------------
    SwapChainSupportDetails support = querySwapChainSupport(physicalDevice);

    // ---------------------------------------------------------------
    // ② 从"支持的格式"里挑一个
    // chooseSwapSurfaceFormat 的规则：
    //   优先 B8G8R8A8_SRGB + SRGB_NONLINEAR_KHR（最常见、最兼容）
    //   没有就退回 formats[0]
    // 返回的是"格式 + 色彩空间"二元组，两个都要填进交换链
    // ---------------------------------------------------------------
    VkSurfaceFormatKHR surfaceFormat = chooseSwapSurfaceFormat(support.formats);

    // ---------------------------------------------------------------
    // ③ 从"支持的呈现模式"里挑一个
    // chooseSwapPresentMode 的规则：
    //   优先 MAILBOX（三缓冲、低延迟、无撕裂）
    //   没有就退回 FIFO（垂直同步，规范保证一定支持）
    // ---------------------------------------------------------------
    VkPresentModeKHR presentMode = chooseSwapPresentMode(support.presentModes);

    // ---------------------------------------------------------------
    // ④ 算出最终图像尺寸
    // 规则：
    //   若 capabilities.currentExtent != UINT32_MAX，
    //     直接用 currentExtent（窗口系统指定了精确尺寸）
    //   否则（= UINT32_MAX）由应用自己决定，取窗口 framebuffer 大小，
    //     并 clamp 到 [minImageExtent, maxImageExtent]
    // ---------------------------------------------------------------
    VkExtent2D extent = chooseSwapExtent(support.capabilities);

    // ---------------------------------------------------------------
    // ⑤ 决定交换链里放几张图
    // 规范建议：至少 minImageCount + 1，避免驱动偶尔"卡住"时
    // 应用还要等，多一张当缓冲。
    // 但不能超过 maxImageCount（若 maxImageCount == 0 表示无上限）。
    // ---------------------------------------------------------------
    uint32_t imageCount = support.capabilities.minImageCount + 1;
    if (support.capabilities.maxImageCount > 0 && imageCount > support.capabilities.maxImageCount)
        imageCount = support.capabilities.maxImageCount;

    // ---------------------------------------------------------------
    // ⑥ 组装 VkSwapchainCreateInfoKHR
    // ---------------------------------------------------------------
    VkSwapchainCreateInfoKHR createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;

    // 绑定的窗口表面（之前 glfwCreateWindowSurface 创建的）
    createInfo.surface = surface;

    // 最少几张图（驱动可能给得更多，但不给更少）
    createInfo.minImageCount = imageCount;

    // 像素格式 + 色彩空间（从 ② 来）
    createInfo.imageFormat    = surfaceFormat.format;
    createInfo.imageColorSpace = surfaceFormat.colorSpace;

    // 图像尺寸（从 ④ 来）
    createInfo.imageExtent = extent;

    // 图像数组层数：普通 2D 交换链就是 1 层；
    // VR/立体渲染才用 2 层（左右眼各一层）
    createInfo.imageArrayLayers = 1;

    // 图像用途：这里只用作"颜色附件"（渲染目标）。
    // 如果要在交换链图像上做后处理，还得加 VK_IMAGE_USAGE_TRANSFER_SRC_BIT
    // 之类的位
    createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;

    // ---------------------------------------------------------------
    // ⑦ 共享模式
    // 交换链图像会被 graphicsQueue 写、presentQueue 读。
    // 若这两个队列属于同一个队列族 → 用 EXCLUSIVE（性能略好）
    // 若属于不同队列族     → 用 CONCURRENT（显式声明"多族共享"）
    // 否则 Vulkan 不允许跨族访问，会报错。
    // ---------------------------------------------------------------
    QueueFamilyIndices indices = findQueueFamilies(physicalDevice);
    uint32_t familyIndices[] = {
        indices.graphicsFamily.value(), indices.presentFamily.value() };

    if (indices.graphicsFamily != indices.presentFamily) {
        // 图形族 ≠ 显示族：必须用 CONCURRENT 并列出涉及的族
        createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
        createInfo.queueFamilyIndexCount = 2;
        createInfo.pQueueFamilyIndices = familyIndices;
    } else {
        // 同一个族：EXCLUSIVE，所有权明确，驱动可以做更多优化
        createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        // queueFamilyIndexCount / pQueueFamilyIndices 此时不需要填
    }

    // ---------------------------------------------------------------
    // ⑧ 表面变换
    // 比如窗口系统要求旋转 90°（手机/平板常见）。
    // currentTransform 表示"当前应使用的变换"，
    // 一般桌面平台是 IDENTITY（不变）。
    // ---------------------------------------------------------------
    createInfo.preTransform = support.capabilities.currentTransform;

    // ---------------------------------------------------------------
    // ⑨ 合成 alpha 模式
    // 窗口系统和其它窗口（比如任务栏、其它应用）合成时，
    // OPAQUE 表示"不透明，直接盖住后面"，最常用。
    // 其它还有 PRE_MULTIPLIED / POST_MULTIPLIED / INHERIT。
    // ---------------------------------------------------------------
    createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;

    // 呈现模式（从 ③ 来）
    createInfo.presentMode = presentMode;

    // ---------------------------------------------------------------
    // ⑩ clipped
    // VK_TRUE：只渲染可见区域，窗口被遮挡/部分移出屏幕时节省工作。
    // VK_FALSE：即使像素不可见也照常渲染（极少需要）。
    // ---------------------------------------------------------------
    createInfo.clipped = VK_TRUE;

    // oldSwapchain：窗口 resize 时重建交换链要传旧交换链，
    // 这里首次创建，传 VK_NULL_HANDLE（默认值 {} 就是它）。
    // 教程当前不支持 resize，所以这一项留空。

    // ---------------------------------------------------------------
    // ⑪ 创建交换链
    // ---------------------------------------------------------------
    if (vkCreateSwapchainKHR(device, &createInfo, nullptr, &swapChain) != VK_SUCCESS)
        throw std::runtime_error("failed to create swap chain");

    // ---------------------------------------------------------------
    // ⑫ 捞出交换链里的图像
    // 又是"查两次"模式，但注意：这次 imageCount 是输入+输出
    //   第一次：Vulkan 把"实际给了几张"写进 imageCount
    //   第二次：把图像句柄填进 swapChainImages
    // 实际数量可能 > 你请求的 minImageCount（驱动喜欢多给几张）。
    // ---------------------------------------------------------------
    vkGetSwapchainImagesKHR(device, swapChain, &imageCount, nullptr);
    swapChainImages.resize(imageCount);
    vkGetSwapchainImagesKHR(device, swapChain, &imageCount, swapChainImages.data());

    // ---------------------------------------------------------------
    // ⑬ 把格式和尺寸存为成员变量
    // 后面创建 ImageView、RenderPass、Framebuffer、Pipeline 时都要用
    // ---------------------------------------------------------------
    swapChainImageFormat = surfaceFormat.format;
    swapChainExtent = extent;
}

void createImageViews() {
    // 交换链每张图都要一个 View，先按图像数量分配 vector
    swapChainImageViews.resize(swapChainImages.size());

    for (size_t i = 0; i < swapChainImages.size(); i++) {
        // ---------------------------------------------------------------
        // ① 构造 ImageView 创建信息
        // ---------------------------------------------------------------
        VkImageViewCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;

        // 绑定的源图像（交换链里第 i 张）
        createInfo.image = swapChainImages[i];

        // 视图类型：2D。其它选项：
        //   VK_IMAGE_VIEW_TYPE_1D / 2D / 3D / CUBE / 1D_ARRAY / 2D_ARRAY
        createInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;

        // 视图的格式。通常跟图像本身的格式一致。
        // 特殊场景可以不同（比如用 SRGB view 读 UNORM 图），
        // 但有严格兼容性规则，入门别乱改。
        createInfo.format = swapChainImageFormat;

        // ---------------------------------------------------------------
        // ② 通道 swizzle
        // IDENTITY 表示"RGBA 保持原样，不做任何通道重排"。
        // 如果需要把 BGR 当 RGB 读，可以改成：
        //   .r = VK_COMPONENT_SWIZZLE_B;
        //   .b = VK_COMPONENT_SWIZZLE_R;
        // 交换链这里不需要，全部 IDENTITY 即可。
        // ---------------------------------------------------------------
        createInfo.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;

        // ---------------------------------------------------------------
        // ③ subresourceRange：这个 View 覆盖图像的哪一部分
        // 一个 VkImage 可能是：多层 mipmap × 多层数组 × 多个 aspect
        // 这里声明"只用 color 方面、0 级 mipmap 到 0 级、第 0 层数组到第 0 层"
        // ---------------------------------------------------------------
        // 颜色图像：COLOR_BIT。
        // 深度模板图像会是 DEPTH_BIT / STENCIL_BIT / 两者组合
        createInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;

        // mipmap 起始层级：0（最清晰的原始分辨率）
        createInfo.subresourceRange.baseMipLevel = 0;

        // mipmap 层数：1（只取第一级）。
        // 交换链图像通常没有 mipmap，所以固定 1
        createInfo.subresourceRange.levelCount = 1;

        // 数组层起始索引：0
        createInfo.subresourceRange.baseArrayLayer = 0;

        // 数组层数：1（普通 2D 图像）
        // VR 立体渲染时交换链 imageArrayLayers = 2，
        // 那时要么 layerCount = 2，要么建两个 View 各取一层
        createInfo.subresourceRange.layerCount = 1;

        // ---------------------------------------------------------------
        // ④ 真正创建 View
        // ---------------------------------------------------------------
        if (vkCreateImageView(device, &createInfo, nullptr, &swapChainImageViews[i]) != VK_SUCCESS)
            throw std::runtime_error("failed to create image view");
    }
}

    // ---------- Render Pass ----------
void createRenderPass() {
    // ================================================================
    // 第一部分：描述附件（Attachment）
    // 附件 = 渲染时用到的图像。这里只有一个：颜色缓冲。
    // 交换链图像本身不会直接绑，要通过 Framebuffer + ImageView 绑；
    // 而 RenderPass 描述的是"这一类附件在渲染流程中怎么被使用"。
    // ================================================================
    VkAttachmentDescription colorAttachment{};

    // 附件格式必须与将要绑定的 Framebuffer 的 ImageView 格式一致，
    // 否则 vkCreateFramebuffer 会报错 VUID-VkFramebufferCreateInfo-pAttachments-00891。
    colorAttachment.format = swapChainImageFormat;

    // 采样数。1 = 不做 MSAA（多重采样抗锯齿）。
    // 开启 MSAA 时要改为 4 或 8，并且还需要额外的 resolve 附件。
    colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;

    // loadOp：渲染通道开始时，附件里已有的内容怎么处理。
    //   CLEAR     → 用 clearValue 清空（vkCmdBeginRenderPass 时传入）
    //   LOAD      → 保留原有内容
    //   DONT_CARE → 驱动随便处理，可跳过读取（最快，但内容不可预期）
    // 这里要每帧重新绘制整个画面，所以 CLEAR 清成背景色。
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;

    // storeOp：渲染通道结束后，附件内容怎么处理。
    //   STORE     → 保留内容（后面要 display，必须保留）
    //   DONT_CARE → 不要了（例如临时深度缓冲，省带宽）
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;

    // 模板缓冲的 load/store：本程序不用模板缓冲，DONT_CARE 即可。
    // 只有深度/模板附件才需要关心这两项。
    colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;

    // initialLayout：进入 render pass 时，图像处于什么布局。
    //   UNDEFINED 表示"我不关心原来的内容/布局"。
    //   配合 loadOp = CLEAR 使用非常常见：反正要清空，旧布局无所谓。
    //   用 UNDEFINED 还允许驱动跳过"从旧布局转换到新布局"的数据搬运。
    colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    // finalLayout：render pass 结束后，图像自动转到什么布局。
    //   PRESENT_SRC_KHR 表示"准备用于显示"，呈现引擎要求交换链图像
    //   在 present 前必须处于这个布局。
    //   Vulkan 会在 vkCmdEndRenderPass 时自动做这次布局转换。
    colorAttachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    // ================================================================
    // 第二部分：子通道对附件的引用（Reference）
    // Subpass = render pass 内部的阶段，可以读写附件。
    // 引用把"附件数组的第几个"和"子通道里用什么布局"绑起来。
    // ================================================================
    VkAttachmentReference colorRef{};

    // 指向附件数组的第 0 个（即上面的 colorAttachment）。
    // 这是索引，不是指针，多个子通道可以引用同一附件。
    colorRef.attachment = 0;

    // 子通道内部希望附件处于 COLOR_ATTACHMENT_OPTIMAL 布局。
    // 这是 GPU 写颜色时性能最佳的布局。
    // Vulkan 会自动做转换：initialLayout → 这个布局（进子通道时）
    //                     → finalLayout（出子通道时）
    colorRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    // ================================================================
    // 第三部分：子通道描述
    // ================================================================
    VkSubpassDescription subpass{};

    // 这个子通道是图形管线（不是计算管线）。
    // RenderPass 也能包含 compute subpass（Vulkan 1.1+）。
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;

    // 颜色附件引用数组
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorRef;

    // 其它可能用到的引用类型（本教程不需要）：
    //   pInputAttachments        → 输入附件（读取，例如延迟渲染 G-buffer）
    //   pResolveAttachments      → MSAA 的 resolve 目标
    //   pDepthStencilAttachment  → 深度/模板附件
    //   preserveAttachmentCount  → 子通道结束后内容仍需保留的附件

    // ================================================================
    // 第四部分：子通道依赖（同步）
    // 依赖四要素：srcSubpass/srcStage/srcAccess → dstSubpass/dstStage/dstAccess
    // 语义："源子通道的源阶段完成源访问后，才允许目标子通道的目标阶段做目标访问"
    // ================================================================
    VkSubpassDependency dependency{};

    // 源：SUBPASS_EXTERNAL 表示 render pass 外部（即本 pass 开始之前）。
    // 目标：0，即本 render pass 的第一个子通道。
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass = 0;

    // 源阶段：颜色输出阶段。
    // 目的：等待"上一帧向同一交换链图像写颜色"的操作完成，
    // 避免和当前帧的颜色写入产生竞争。
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;

    // 源访问：0 = 无特定访问类型需要等待。
    // 更严格的写法是 VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT，
    // 但配合布局转换时 0 通常也够用（教程选择简单写法）。
    dependency.srcAccessMask = 0;

    // 目标阶段/访问：子通道写颜色之前，必须等上面的源完成。
    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    // ================================================================
    // 第五部分：组装并创建 Render Pass
    // ================================================================
    VkRenderPassCreateInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;

    // 附件数组
    renderPassInfo.attachmentCount = 1;
    renderPassInfo.pAttachments = &colorAttachment;

    // 子通道数组
    renderPassInfo.subpassCount = 1;
    renderPassInfo.pSubpasses = &subpass;

    // 依赖数组
    renderPassInfo.dependencyCount = 1;
    renderPassInfo.pDependencies = &dependency;

    // 创建
    if (vkCreateRenderPass(device, &renderPassInfo, nullptr, &renderPass) != VK_SUCCESS)
        throw std::runtime_error("failed to create render pass");
}

    // ---------- 图形管线 ----------
    static std::vector<char> readFile(const std::string& filename) {
        std::ifstream file(filename, std::ios::ate | std::ios::binary);
        if (!file.is_open()) throw std::runtime_error("failed to open file: " + filename);
        size_t size = (size_t)file.tellg();
        std::vector<char> buffer(size);
        file.seekg(0);
        file.read(buffer.data(), size);
        return buffer;
    }

    VkShaderModule createShaderModule(const std::vector<char>& code) {
        VkShaderModuleCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        createInfo.codeSize = code.size();
        createInfo.pCode = reinterpret_cast<const uint32_t*>(code.data());
        VkShaderModule module;
        if (vkCreateShaderModule(device, &createInfo, nullptr, &module) != VK_SUCCESS)
            throw std::runtime_error("failed to create shader module");
        return module;
    }
    void createGraphicsPipeline() {
        std::string shaderDir = SHADER_OUTPUT_DIR;

        auto vertShaderCode = readFile(shaderDir + "/triangleVS.spv");
        auto fragShaderCode = readFile(shaderDir + "/triangleFS.spv");
        VkShaderModule vertModule = createShaderModule(vertShaderCode);
        VkShaderModule fragModule = createShaderModule(fragShaderCode);

        VkPipelineShaderStageCreateInfo vertStage{};
        vertStage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        vertStage.stage = VK_SHADER_STAGE_VERTEX_BIT;
        vertStage.module = vertModule;
        vertStage.pName = "main";

        VkPipelineShaderStageCreateInfo fragStage{};
        fragStage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        fragStage.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        fragStage.module = fragModule;
        fragStage.pName = "main";

        VkPipelineShaderStageCreateInfo stages[] = { vertStage, fragStage };

        // 顶点输入
        VkVertexInputBindingDescription binding{};
        binding.binding = 0;
        binding.stride = sizeof(Vertex);
        binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
        //顶点属性
        std::array<VkVertexInputAttributeDescription, 2> attributeDescriptions{};
        attributeDescriptions[0].binding = 0;
        attributeDescriptions[0].location = 0;
        attributeDescriptions[0].format = VK_FORMAT_R32G32_SFLOAT;
        attributeDescriptions[0].offset = offsetof(Vertex, pos);
        attributeDescriptions[1].binding = 0;
        attributeDescriptions[1].location = 1;
        attributeDescriptions[1].format = VK_FORMAT_R32G32B32_SFLOAT;
        attributeDescriptions[1].offset = offsetof(Vertex, color);
        //顶点输入状态
        VkPipelineVertexInputStateCreateInfo vertexInput{};
        vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
        vertexInput.vertexBindingDescriptionCount = 1;
        vertexInput.pVertexBindingDescriptions = &binding;
        vertexInput.vertexAttributeDescriptionCount = static_cast<uint32_t>(attributeDescriptions.size());
        vertexInput.pVertexAttributeDescriptions = attributeDescriptions.data();

        VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
        inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        inputAssembly.primitiveRestartEnable = VK_FALSE;

        VkViewport viewport{};
        viewport.x = 0.0f; viewport.y = 0.0f;
        viewport.width = (float)swapChainExtent.width;
        viewport.height = (float)swapChainExtent.height;
        viewport.minDepth = 0.0f; viewport.maxDepth = 1.0f;

        VkRect2D scissor{};
        scissor.offset = {0, 0};
        scissor.extent = swapChainExtent;
        // 视口状态
        VkPipelineViewportStateCreateInfo viewportState{};
        viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        viewportState.viewportCount = 1;
        viewportState.pViewports = &viewport;
        viewportState.scissorCount = 1;
        viewportState.pScissors = &scissor;

        VkPipelineRasterizationStateCreateInfo rasterizer{};
        rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        rasterizer.depthClampEnable = VK_FALSE;
        rasterizer.rasterizerDiscardEnable = VK_FALSE;
        rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
        rasterizer.lineWidth = 1.0f;
        // 修复：由于顶点顺序是逆时针，这里改为剔除背面并指定逆时针为正面，或者直接关闭剔除
        rasterizer.cullMode = VK_CULL_MODE_NONE; 
        rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE; 
        rasterizer.depthBiasEnable = VK_FALSE;

        VkPipelineMultisampleStateCreateInfo multisampling{};
        multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        multisampling.sampleShadingEnable = VK_FALSE;
        multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

        VkPipelineColorBlendAttachmentState colorBlendAttachment{};
        colorBlendAttachment.colorWriteMask =
            VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
            VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        colorBlendAttachment.blendEnable = VK_FALSE;

        VkPipelineColorBlendStateCreateInfo colorBlending{};
        colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        colorBlending.logicOpEnable = VK_FALSE;
        colorBlending.attachmentCount = 1;
        colorBlending.pAttachments = &colorBlendAttachment;

        VkPipelineLayoutCreateInfo layoutInfo{};
        layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        if (vkCreatePipelineLayout(device, &layoutInfo, nullptr, &pipelineLayout) != VK_SUCCESS)
            throw std::runtime_error("failed to create pipeline layout");

        VkGraphicsPipelineCreateInfo pipelineInfo{};
        pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        pipelineInfo.stageCount = 2;
        pipelineInfo.pStages = stages;
        pipelineInfo.pVertexInputState = &vertexInput;
        pipelineInfo.pInputAssemblyState = &inputAssembly;
        pipelineInfo.pViewportState = &viewportState;
        pipelineInfo.pRasterizationState = &rasterizer;
        pipelineInfo.pMultisampleState = &multisampling;
        pipelineInfo.pColorBlendState = &colorBlending;
        pipelineInfo.layout = pipelineLayout;
        pipelineInfo.renderPass = renderPass;
        pipelineInfo.subpass = 0;

        if (vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &graphicsPipeline) != VK_SUCCESS)
            throw std::runtime_error("failed to create graphics pipeline");

        vkDestroyShaderModule(device, fragModule, nullptr);
        vkDestroyShaderModule(device, vertModule, nullptr);
    }

    void createFramebuffers() {
        swapChainFramebuffers.resize(swapChainImageViews.size());
        for (size_t i = 0; i < swapChainImageViews.size(); i++) {
            VkImageView attachments[] = { swapChainImageViews[i] };

            VkFramebufferCreateInfo framebufferInfo{};
            framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
            framebufferInfo.renderPass = renderPass;
            framebufferInfo.attachmentCount = 1;
            framebufferInfo.pAttachments = attachments;
            framebufferInfo.width = swapChainExtent.width;
            framebufferInfo.height = swapChainExtent.height;
            framebufferInfo.layers = 1;

            if (vkCreateFramebuffer(device, &framebufferInfo, nullptr, &swapChainFramebuffers[i]) != VK_SUCCESS)
                throw std::runtime_error("failed to create framebuffer");
        }
    }

    // ---------- 命令 ----------
    void createCommandPool() {
        QueueFamilyIndices indices = findQueueFamilies(physicalDevice);
        VkCommandPoolCreateInfo poolInfo{};
        poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        poolInfo.queueFamilyIndex = indices.graphicsFamily.value();
        if (vkCreateCommandPool(device, &poolInfo, nullptr, &commandPool) != VK_SUCCESS)
            throw std::runtime_error("failed to create command pool");
    }

    // ---------- 顶点缓冲 ----------
    uint32_t findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags props) {
        VkPhysicalDeviceMemoryProperties memProps;
        vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memProps);
        for (uint32_t i = 0; i < memProps.memoryTypeCount; i++) {
            if ((typeFilter & (1 << i)) &&
                (memProps.memoryTypes[i].propertyFlags & props) == props)
                return i;
        }
        throw std::runtime_error("failed to find suitable memory type");
    }
    // ---------- 顶点缓冲 ----------
    void createVertexBuffer() {
        VkDeviceSize bufferSize = sizeof(Vertex) * vertices.size();

        VkBufferCreateInfo bufferInfo{};
        bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        bufferInfo.size = bufferSize;
        bufferInfo.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
        bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

        if (vkCreateBuffer(device, &bufferInfo, nullptr, &vertexBuffer) != VK_SUCCESS)
            throw std::runtime_error("failed to create vertex buffer");

        VkMemoryRequirements memReq;
        vkGetBufferMemoryRequirements(device, vertexBuffer, &memReq);

        VkMemoryAllocateInfo allocInfo{};
        allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocInfo.allocationSize = memReq.size;
        allocInfo.memoryTypeIndex = findMemoryType(memReq.memoryTypeBits,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

        if (vkAllocateMemory(device, &allocInfo, nullptr, &vertexBufferMemory) != VK_SUCCESS)
            throw std::runtime_error("failed to allocate vertex buffer memory");

        vkBindBufferMemory(device, vertexBuffer, vertexBufferMemory, 0);

        void* data;
        vkMapMemory(device, vertexBufferMemory, 0, bufferSize, 0, &data);
        memcpy(data, vertices.data(), (size_t)bufferSize);
        vkUnmapMemory(device, vertexBufferMemory);
    }

    void createCommandBuffers() {
        // ==========================================
        // 修复：此处必须与交换链图像数量一致，否则会数组越界崩溃
        // ==========================================
        commandBuffers.resize(swapChainFramebuffers.size());
        
        VkCommandBufferAllocateInfo allocInfo{};
        allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocInfo.commandPool = commandPool;
        allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocInfo.commandBufferCount = (uint32_t)commandBuffers.size();

        if (vkAllocateCommandBuffers(device, &allocInfo, commandBuffers.data()) != VK_SUCCESS)
            throw std::runtime_error("failed to allocate command buffers");

        for (size_t i = 0; i < commandBuffers.size(); i++) {
            VkCommandBufferBeginInfo beginInfo{};
            beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
            vkBeginCommandBuffer(commandBuffers[i], &beginInfo);

            VkRenderPassBeginInfo renderPassInfo{};
            renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
            renderPassInfo.renderPass = renderPass;
            renderPassInfo.framebuffer = swapChainFramebuffers[i];
            renderPassInfo.renderArea.offset = {0, 0};
            renderPassInfo.renderArea.extent = swapChainExtent;

            VkClearValue clearColor = {{{0.0f, 0.0f, 0.0f, 1.0f}}};
            renderPassInfo.clearValueCount = 1;
            renderPassInfo.pClearValues = &clearColor;

            vkCmdBeginRenderPass(commandBuffers[i], &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);
            vkCmdBindPipeline(commandBuffers[i], VK_PIPELINE_BIND_POINT_GRAPHICS, graphicsPipeline);

            VkBuffer vertexBuffers[] = { vertexBuffer };
            VkDeviceSize offsets[] = { 0 };
            vkCmdBindVertexBuffers(commandBuffers[i], 0, 1, vertexBuffers, offsets);

            vkCmdDraw(commandBuffers[i], 3, 1, 0, 0);
            vkCmdEndRenderPass(commandBuffers[i]);

            if (vkEndCommandBuffer(commandBuffers[i]) != VK_SUCCESS)
                throw std::runtime_error("failed to record command buffer");
        }
    }

    void createSyncObjects() {
        imageAvailableSemaphores.resize(MAX_FRAMES_IN_FLIGHT);
        renderFinishedSemaphores.resize(MAX_FRAMES_IN_FLIGHT);
        inFlightFences.resize(MAX_FRAMES_IN_FLIGHT);

        VkSemaphoreCreateInfo semInfo{};
        semInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

        VkFenceCreateInfo fenceInfo{};
        fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

        for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
            if (vkCreateSemaphore(device, &semInfo, nullptr, &imageAvailableSemaphores[i]) != VK_SUCCESS ||
                vkCreateSemaphore(device, &semInfo, nullptr, &renderFinishedSemaphores[i]) != VK_SUCCESS ||
                vkCreateFence(device, &fenceInfo, nullptr, &inFlightFences[i]) != VK_SUCCESS)
                throw std::runtime_error("failed to create sync objects");
        }
    }

    // ---------- 主循环 ----------
    void drawFrame() {
        vkWaitForFences(device, 1, &inFlightFences[currentFrame], VK_TRUE, UINT64_MAX);

        uint32_t imageIndex;
        vkAcquireNextImageKHR(device, swapChain, UINT64_MAX,
            imageAvailableSemaphores[currentFrame], VK_NULL_HANDLE, &imageIndex);

        VkSubmitInfo submitInfo{};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;

        VkSemaphore waitSemaphores[] = { imageAvailableSemaphores[currentFrame] };
        VkPipelineStageFlags waitStages[] = { VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT };
        submitInfo.waitSemaphoreCount = 1;
        submitInfo.pWaitSemaphores = waitSemaphores;
        submitInfo.pWaitDstStageMask = waitStages;
        submitInfo.commandBufferCount = 1;
        submitInfo.pCommandBuffers = &commandBuffers[imageIndex];

        VkSemaphore signalSemaphores[] = { renderFinishedSemaphores[currentFrame] };
        submitInfo.signalSemaphoreCount = 1;
        submitInfo.pSignalSemaphores = signalSemaphores;

        vkResetFences(device, 1, &inFlightFences[currentFrame]);

        if (vkQueueSubmit(graphicsQueue, 1, &submitInfo, inFlightFences[currentFrame]) != VK_SUCCESS)
            throw std::runtime_error("failed to submit draw command buffer");

        VkPresentInfoKHR presentInfo{};
        presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        presentInfo.waitSemaphoreCount = 1;
        presentInfo.pWaitSemaphores = signalSemaphores;
        VkSwapchainKHR swapChains[] = { swapChain };
        presentInfo.swapchainCount = 1;
        presentInfo.pSwapchains = swapChains;
        presentInfo.pImageIndices = &imageIndex;

        vkQueuePresentKHR(presentQueue, &presentInfo);



        currentFrame = (currentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
    }

    void mainLoop() {
        while (!glfwWindowShouldClose(window)) {
            glfwPollEvents();
            drawFrame();
        }
        vkDeviceWaitIdle(device);
    }

    // ---------- 清理 ----------
    void cleanup() {
        for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
            vkDestroySemaphore(device, imageAvailableSemaphores[i], nullptr);
            vkDestroySemaphore(device, renderFinishedSemaphores[i], nullptr);
            vkDestroyFence(device, inFlightFences[i], nullptr);
        }
        vkDestroyBuffer(device, vertexBuffer, nullptr);
        vkFreeMemory(device, vertexBufferMemory, nullptr);
        vkDestroyCommandPool(device, commandPool, nullptr);
        for (auto fb : swapChainFramebuffers) vkDestroyFramebuffer(device, fb, nullptr);
        vkDestroyPipeline(device, graphicsPipeline, nullptr);
        vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        vkDestroyRenderPass(device, renderPass, nullptr);
        for (auto iv : swapChainImageViews) vkDestroyImageView(device, iv, nullptr);
        vkDestroySwapchainKHR(device, swapChain, nullptr);
        vkDestroyDevice(device, nullptr);
        vkDestroySurfaceKHR(instance, surface, nullptr);
        if (enableValidationLayers) {
         DestroyDebugUtilsMessengerEXT(instance, debugMessenger, nullptr);
        }
        vkDestroyInstance(instance, nullptr);

        glfwDestroyWindow(window);
        glfwTerminate();
    }
};

int main() {
    HelloTriangleApplication app;
    try {
        app.run();
    } catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}