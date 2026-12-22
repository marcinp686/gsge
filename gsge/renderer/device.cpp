#include "device.h"

Device::Device(const std::shared_ptr<Instance> &instance, const DeviceCreateOptions &options)
    : instance(instance), createOptions(options)
{
    pickPhysicalDevice();
    selectPhysicalDevFeatures();
    findQueueFamilies();
    createLogicalDevice();
    createQueues();
    /* querySurfaceCapabilities();
     enumerateSurfaceFormats();
     enumerateSurfacePresentModes();*/
}

Device::~Device()
{
    vkDestroyDevice(device, nullptr);

    SPDLOG_TRACE("[Device] Destroyed");
}

VkPhysicalDevice Device::getPhysicalDeviceHandle() const
{
    return physicalDevice;
}

const PhysicalDeviceInfo &Device::getDeviceInfo() const
{
    return selectedDeviceInfo;
}

uint32_t Device::getGraphicsQueueFamilyIdx() const
{
    return graphicsQueueFamilyIdx;
}

uint32_t Device::getComputeQueueFamilyIdx() const
{
    return computeQueueFamilyIdx;
}

uint32_t Device::getTransferQueueFamilyIdx() const
{
    return transferQueueFamilyIdx;
}

uint32_t Device::getPresentQueueFamilyIdx() const
{
    return presentQueueFamilyIdx;
}

VkQueue Device::getGraphicsQueue() const
{
    return graphicsQueue;
}

VkQueue Device::getComputeQueue() const
{
    return computeQueue;
}

VkQueue Device::getTransferQueue() const
{
    return transferQueue;
}

VkQueue Device::getPresentQueue() const
{
    return presentQueue;
}

bool Device::hasGraphicsSupport() const
{
    return graphicsQueueFamilyIdx != VK_QUEUE_FAMILY_IGNORED;
}

bool Device::hasComputeSupport() const
{
    return computeQueueFamilyIdx != VK_QUEUE_FAMILY_IGNORED;
}

bool Device::hasPresentSupport() const
{
    return presentQueueFamilyIdx != VK_QUEUE_FAMILY_IGNORED;
}

bool Device::checkDeviceExtensionSupport(VkPhysicalDevice dev, const std::vector<const char *> &requiredExtensions)
{
    if (requiredExtensions.empty())
        return true;

    // Ask for number of extensions supported by the device
    uint32_t extensionCount{0};
    GSGE_CHECK_RESULT(vkEnumerateDeviceExtensionProperties(dev, nullptr, &extensionCount, nullptr));

    std::vector<VkExtensionProperties> availableExtensions(extensionCount);
    GSGE_CHECK_RESULT(vkEnumerateDeviceExtensionProperties(dev, nullptr, &extensionCount, availableExtensions.data()));

    // Check if each required extension is supported by the driver
    for (const char *required : requiredExtensions)
    {
        bool found{false};
        for (const auto &ext : availableExtensions)
        {
            if (std::strcmp(required, ext.extensionName) == 0)
            {
                found = true;
                break;
            }
        }
        if (!found)
            return false;
    }

    return true;
}

std::vector<PhysicalDeviceInfo> Device::enumeratePhysicalDevices(VkInstance instance, const DeviceCreateOptions &options)
{
    uint32_t deviceCount{0};
    GSGE_CHECK_RESULT(vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr));

    if (deviceCount == 0)
    {
        SPDLOG_CRITICAL("[Device] Failed to find GPUs with Vulkan support!");
        std::runtime_error("[Device] Failed to find GPUs with Vulkan support!");
    }

    std::vector<VkPhysicalDevice> devices(deviceCount);
    GSGE_CHECK_RESULT(vkEnumeratePhysicalDevices(instance, &deviceCount, devices.data()));

    std::vector<PhysicalDeviceInfo> results(deviceCount);
    for (auto &dev : devices)
    {
        results.emplace_back(evaluatePhysicalDevice(dev, options));
    }

    std::sort(results.begin(), results.end(),
              [](const PhysicalDeviceInfo &a, const PhysicalDeviceInfo &b) { return a.score > b.score; });

    return results;
}

PhysicalDeviceInfo Device::evaluatePhysicalDevice(VkPhysicalDevice dev, const DeviceCreateOptions &options)
{
    PhysicalDeviceInfo info{.handle = dev};

    VkPhysicalDeviceMaintenance4Properties deviceMaintenance4Properties{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_4_PROPERTIES};

    VkPhysicalDeviceProperties2 deviceProperties2{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,
                                                  .pNext = &deviceMaintenance4Properties};

    vkGetPhysicalDeviceProperties2(dev, &deviceProperties2);

    info.name = deviceProperties2.properties.deviceName;
    info.vendorID = deviceProperties2.properties.vendorID;
    info.deviceType = deviceProperties2.properties.deviceType;
    info.apiVersion = deviceProperties2.properties.apiVersion;
    info.maxBufferSizeMB = static_cast<uint64_t>(deviceMaintenance4Properties.maxBufferSize) / 1024ULL / 1024ULL;

    // Read the available memory properties
    VkPhysicalDeviceMemoryProperties memProps{};
    vkGetPhysicalDeviceMemoryProperties(dev, &memProps);
    uint64_t totalDeviceLocalBytes = 0;
    for (uint32_t i = 0; i < memProps.memoryHeapCount; ++i)
    {
        if ((memProps.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) != 0) // Only local (device) memory
        {
            totalDeviceLocalBytes += memProps.memoryHeaps[i].size;
        }
    }

    info.totalDeviceLocalMemoryMB = totalDeviceLocalBytes / (1024ULL * 1024ULL);
    info.supportsSwapchainExtension = checkDeviceExtensionSupport(dev, {VK_KHR_SWAPCHAIN_EXTENSION_NAME});

    // Discover queue families properties
    uint32_t queueFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties2(dev, &queueFamilyCount, nullptr);
    std::vector<VkQueueFamilyProperties2> qProps(queueFamilyCount, {VK_STRUCTURE_TYPE_QUEUE_FAMILY_PROPERTIES_2});
    vkGetPhysicalDeviceQueueFamilyProperties2(dev, &queueFamilyCount, qProps.data());

    // Check each non-empty queue family capabilites
    for (uint32_t i = 0; i < queueFamilyCount; ++i)
    {
        if (qProps[i].queueFamilyProperties.queueCount == 0) // Skip empty queues
            continue;

        const VkQueueFlags flags = qProps[i].queueFamilyProperties.queueFlags;
        if ((flags & VK_QUEUE_GRAPHICS_BIT) != 0)
            info.supportsGraphics = true;
        if ((flags & VK_QUEUE_COMPUTE_BIT) != 0)
            info.supportsCompute = true;
        if ((flags & VK_QUEUE_TRANSFER_BIT) != 0)
            info.supportsTransfer = true;

        // Check for present support if surface handle is defined
        if (options.surface != VK_NULL_HANDLE && !info.supportsPresent)
        {
            VkBool32 presentSupport = VK_FALSE;
            GSGE_CHECK_RESULT(vkGetPhysicalDeviceSurfaceSupportKHR(dev, i, options.surface, &presentSupport));
            if (presentSupport == VK_TRUE)
                info.supportsPresent = true;
        }
    }

    if (info.apiVersion < VK_API_VERSION_1_3)
        return info; // score = 0

    physicalDeviceFeatures candidateFeatures{};
    candidateFeatures.v13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
    candidateFeatures.v12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
    candidateFeatures.v12.pNext = &candidateFeatures.v13;
    candidateFeatures.v11.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES;
    candidateFeatures.v11.pNext = &candidateFeatures.v12;
    candidateFeatures.v10.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    candidateFeatures.v10.pNext = &candidateFeatures.v11;
    vkGetPhysicalDeviceFeatures2(dev, &candidateFeatures.v10);

    if (!candidateFeatures.v13.synchronization2)
        return info;

    if (options.requireGraphics && (!info.supportsGraphics || !candidateFeatures.v10.features.geometryShader))
        return info;

    if (options.requireCompute && !info.supportsCompute)
        return info;

    if (options.surface != VK_NULL_HANDLE && (!info.supportsPresent || !info.supportsSwapchainExtension))
        return info;

    uint64_t score = 0;

    // Discrete GPUs have a significant performance advantage
    if (info.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)
        score += 1000;

    // Calculate the score's vram capacity part
    score += info.totalDeviceLocalMemoryMB;
    score += info.maxBufferSizeMB;
    score += deviceProperties2.properties.limits.maxImageDimension2D;

    info.score = score;

    SPDLOG_TRACE("[Device] Evaluated: {} ({}.{}.{}), VRAM={} MB, maxBufferSize={} MB, present={}, score={}", info.name,
                 VK_API_VERSION_MAJOR(info.apiVersion), VK_API_VERSION_MINOR(info.apiVersion),
                 VK_API_VERSION_PATCH(info.apiVersion), info.totalDeviceLocalMemoryMB, info.maxBufferSizeMB, info.supportsPresent,
                 info.score);

    return info;
}

void Device::pickPhysicalDevice()
{
    const std::vector<PhysicalDeviceInfo> candidates = enumeratePhysicalDevices(*instance, createOptions);

    // Support two methods - manual GPU selection by the user and automatic ranking
    if (createOptions.physicalDevice != VK_NULL_HANDLE)
    {
        // Find requested GPU in the candidates list
        auto it = std::find_if(candidates.begin(), candidates.end(),
                               [this](const PhysicalDeviceInfo &c) { return c.handle == createOptions.physicalDevice; });
        if (it == candidates.end() || it->score == 0)
        {
            throw std::runtime_error("[Device] Requested physical device is not available or does not meet requirements!");
        }
        selectedDeviceInfo = *it;
    }
    else
    {
        // Automatic mode - select the first device in the sorted (desc) list
        if (candidates.empty() || candidates.front().score == 0)
        {
            throw std::runtime_error("[Device] Failed to find a suitable GPU!");
        }
        selectedDeviceInfo = candidates.front();
    }

    physicalDevice = selectedDeviceInfo.handle;
    vendorID = selectedDeviceInfo.vendorID;

    physDevFeaturesAvailable = {};
    physDevFeaturesAvailable.v13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
    physDevFeaturesAvailable.v12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
    physDevFeaturesAvailable.v12.pNext = &physDevFeaturesAvailable.v13;
    physDevFeaturesAvailable.v11.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES;
    physDevFeaturesAvailable.v11.pNext = &physDevFeaturesAvailable.v12;
    physDevFeaturesAvailable.v10.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    physDevFeaturesAvailable.v10.pNext = &physDevFeaturesAvailable.v11;
    vkGetPhysicalDeviceFeatures2(physicalDevice, &physDevFeaturesAvailable.v10);

    SPDLOG_INFO("[Device] Selected GPU: {} (VRAM: {} MB, mode: {}, score: {})", selectedDeviceInfo.name,
                selectedDeviceInfo.totalDeviceLocalMemoryMB, createOptions.surface != VK_NULL_HANDLE ? "present" : "headless",
                selectedDeviceInfo.score);
}

uint64_t Device::rateDeviceSuitability(VkPhysicalDevice dev)
{
    VkPhysicalDeviceMaintenance4Properties deviceMaintenance4Properties{};
    deviceMaintenance4Properties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_4_PROPERTIES;

    VkPhysicalDeviceProperties2 deviceProperties2{};
    deviceProperties2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
    deviceProperties2.pNext = &deviceMaintenance4Properties;

    vkGetPhysicalDeviceProperties2(dev, &deviceProperties2);

    if (deviceProperties2.properties.apiVersion < VK_API_VERSION_1_3)
        return 0;

    physicalDeviceFeatures candidateFeatures{};
    candidateFeatures.v13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
    candidateFeatures.v12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
    candidateFeatures.v12.pNext = &candidateFeatures.v13;
    candidateFeatures.v11.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES;
    candidateFeatures.v11.pNext = &candidateFeatures.v12;
    candidateFeatures.v10.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    candidateFeatures.v10.pNext = &candidateFeatures.v11;
    vkGetPhysicalDeviceFeatures2(dev, &candidateFeatures.v10);

    uint64_t score = 0;

    std::stringstream deviceInfoStr;

    deviceInfoStr << deviceProperties2.properties.deviceName << " ("
                  << VK_API_VERSION_MAJOR(deviceProperties2.properties.apiVersion) << "."
                  << VK_API_VERSION_MINOR(deviceProperties2.properties.apiVersion) << "."
                  << VK_API_VERSION_PATCH(deviceProperties2.properties.apiVersion)
                  << "), maxBufferSize=" << static_cast<uint64_t>(deviceMaintenance4Properties.maxBufferSize) / 1024l / 1024l
                  << " ";

    // Discrete GPUs have a significant performance advantage
    if (deviceProperties2.properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)
        score += 1000;

    score += static_cast<uint64_t>(deviceMaintenance4Properties.maxBufferSize) / 1024l / 1024l;

    // Maximum possible size of textures affects graphics quality
    score += deviceProperties2.properties.limits.maxImageDimension2D;

    if (!candidateFeatures.v10.features.geometryShader || !candidateFeatures.v13.synchronization2)
        return 0;

    SPDLOG_TRACE("[Device] Evaluated: " + deviceInfoStr.str() + " score: " + std::to_string(score));

    return score;
}

void Device::findQueueFamilies()
{
    uint32_t queueFamilyPropertiesCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties2(physicalDevice, &queueFamilyPropertiesCount, nullptr);

    std::vector<VkQueueFamilyProperties2> queueFamilyProperties(queueFamilyPropertiesCount,
                                                                {VK_STRUCTURE_TYPE_QUEUE_FAMILY_PROPERTIES_2});

    vkGetPhysicalDeviceQueueFamilyProperties2(physicalDevice, &queueFamilyPropertiesCount, queueFamilyProperties.data());

    uint32_t i = 0; // index of queue family
    for (const auto &properties : queueFamilyProperties)
    {
        VkBool32 presentationSupport = VK_FALSE;
        if (createOptions.surface != VK_NULL_HANDLE)
        {
            GSGE_CHECK_RESULT(
                vkGetPhysicalDeviceSurfaceSupportKHR(physicalDevice, i, createOptions.surface, &presentationSupport));
        }

        queueFamilies.push_back(QueueFamily{.index = i, .properties = properties, .presentSupport = presentationSupport});
        i++;
    }

    graphicsQueueFamilyIdx = VK_QUEUE_FAMILY_IGNORED;
    computeQueueFamilyIdx = VK_QUEUE_FAMILY_IGNORED;
    transferQueueFamilyIdx = VK_QUEUE_FAMILY_IGNORED;
    presentQueueFamilyIdx = VK_QUEUE_FAMILY_IGNORED;

    for (const auto &family : queueFamilies)
    {
        if (family.properties.queueFamilyProperties.queueCount == 0)
            continue;

        const VkQueueFlags flags = family.properties.queueFamilyProperties.queueFlags;

        if (createOptions.requireGraphics && (flags & VK_QUEUE_GRAPHICS_BIT) != 0)
        {
            if (graphicsQueueFamilyIdx == VK_QUEUE_FAMILY_IGNORED ||
                (family.presentSupport == VK_TRUE && queueFamilies[graphicsQueueFamilyIdx].presentSupport != VK_TRUE))
            {
                graphicsQueueFamilyIdx = family.index;
            }
        }

        // Find a queue family index with presentation if surface was created
        if (createOptions.surface != VK_NULL_HANDLE && presentQueueFamilyIdx == VK_QUEUE_FAMILY_IGNORED &&
            family.presentSupport == VK_TRUE)
        {
            presentQueueFamilyIdx = family.index;
        }

        // Preferably find a dedicated compute queue family that does nothing else
        if (createOptions.requireCompute && (flags & VK_QUEUE_COMPUTE_BIT) != 0 && (flags & VK_QUEUE_GRAPHICS_BIT) == 0 &&
            computeQueueFamilyIdx == VK_QUEUE_FAMILY_IGNORED)
        {
            computeQueueFamilyIdx = family.index;
        }

        // Preferably find a dedicated transfer queue family that does nothing else
        if ((flags & VK_QUEUE_TRANSFER_BIT) != 0 && (flags & VK_QUEUE_GRAPHICS_BIT) == 0 && (flags & VK_QUEUE_COMPUTE_BIT) == 0 &&
            transferQueueFamilyIdx == VK_QUEUE_FAMILY_IGNORED)
        {
            transferQueueFamilyIdx = family.index;
        }
    }

    if (createOptions.requireGraphics && graphicsQueueFamilyIdx == VK_QUEUE_FAMILY_IGNORED)
        throw std::runtime_error("[Device] Failed to find a graphics queue family!");

    // Mix Present with Graphics only when both roles are active and the graphics queue family supports Present
    if (createOptions.surface != VK_NULL_HANDLE && graphicsQueueFamilyIdx != VK_QUEUE_FAMILY_IGNORED &&
        queueFamilies[graphicsQueueFamilyIdx].presentSupport == VK_TRUE)
    {
        presentQueueFamilyIdx = graphicsQueueFamilyIdx;
    }

    // Force the Presentation family only when a surface is available
    if (createOptions.surface != VK_NULL_HANDLE && presentQueueFamilyIdx == VK_QUEUE_FAMILY_IGNORED)
    {
        throw std::runtime_error("[Device] Failed to find a present queue family!");
    }

    // Compute queue fallback only when compute is required
    if (createOptions.requireCompute && computeQueueFamilyIdx == VK_QUEUE_FAMILY_IGNORED)
    {
        for (const auto &family : queueFamilies)
        {
            if (family.properties.queueFamilyProperties.queueCount > 0 &&
                (family.properties.queueFamilyProperties.queueFlags & VK_QUEUE_COMPUTE_BIT) != 0)
            {
                computeQueueFamilyIdx = family.index;
                break;
            }
        }
    }

    if (createOptions.requireCompute && computeQueueFamilyIdx == VK_QUEUE_FAMILY_IGNORED)
    {
        throw std::runtime_error("[Device] Failed to find a compute queue family!");
    }

    if (transferQueueFamilyIdx == VK_QUEUE_FAMILY_IGNORED)
    {
        for (const auto &family : queueFamilies)
        {
            const VkQueueFlags flags = family.properties.queueFamilyProperties.queueFlags;
            if (family.properties.queueFamilyProperties.queueCount > 0 && (flags & VK_QUEUE_TRANSFER_BIT) != 0 &&
                (flags & VK_QUEUE_GRAPHICS_BIT) == 0)
            {
                transferQueueFamilyIdx = family.index;
                break;
            }
        }
    }

    // Transfer queue fallback is for compute also, as per API spec Graphics and Compute guarantee Transfer
    if (transferQueueFamilyIdx == VK_QUEUE_FAMILY_IGNORED)
    {
        transferQueueFamilyIdx =
            (graphicsQueueFamilyIdx != VK_QUEUE_FAMILY_IGNORED) ? graphicsQueueFamilyIdx : computeQueueFamilyIdx;
    }

    // Formatting helper function
    auto formatQueueIdx = [](uint32_t idx) -> std::string {
        return idx == VK_QUEUE_FAMILY_IGNORED ? "N/A" : std::to_string(idx);
    };

    SPDLOG_INFO("[Device] Queue families -> Graphics: {}, Compute: {}, Transfer: {}, Present: {}",
                formatQueueIdx(graphicsQueueFamilyIdx), formatQueueIdx(computeQueueFamilyIdx),
                formatQueueIdx(transferQueueFamilyIdx), formatQueueIdx(presentQueueFamilyIdx));

    constexpr float graphicsQueuePriority = 1.0f;
    constexpr float computeQueuePriority = 1.0f;
    constexpr float transferQueuePriority = 1.0f;
    constexpr float presentQueuePriority = 1.0f;

    if (graphicsQueueFamilyIdx != VK_QUEUE_FAMILY_IGNORED)
    {
        addQueueToCreate(graphicsQueueFamilyIdx, graphicsQueuePriority, &graphicsQueue, "Graphics queue");
    }
    if (computeQueueFamilyIdx != VK_QUEUE_FAMILY_IGNORED)
    {
        addQueueToCreate(computeQueueFamilyIdx, computeQueuePriority, &computeQueue, "Compute queue");
    }
    if (transferQueueFamilyIdx != VK_QUEUE_FAMILY_IGNORED)
    {
        addQueueToCreate(transferQueueFamilyIdx, transferQueuePriority, &transferQueue, "Transfer queue");
    }
    if (presentQueueFamilyIdx != VK_QUEUE_FAMILY_IGNORED && presentQueueFamilyIdx != graphicsQueueFamilyIdx)
    {
        addQueueToCreate(presentQueueFamilyIdx, presentQueuePriority, &presentQueue, "Present queue");
    }
}

void Device::addQueueToCreate(uint32_t familyIdx, float priority, VkQueue *handle, const char *queueName)
{
    if (familyIdx >= queueFamilies.size())
    {
        throw std::out_of_range("[Device] Queue family index out of range!");
    }

    auto &family = queueFamilies[familyIdx];
    const uint32_t maxQueues = family.properties.queueFamilyProperties.queueCount;

    uint32_t queueIdx = 0;
    if (family.priorities.size() < maxQueues)
    {
        queueIdx = static_cast<uint32_t>(family.priorities.size());
        family.priorities.push_back(priority);
    }

    Queue newQueue{
        .index = queueIdx,
        .handle = handle,
        .name = queueName,
    };

    family.queues.push_back(newQueue);
}

void Device::createLogicalDevice()
{
    deviceExtensions.clear();
    // No swapchain needed when not working with a presentation
    if (createOptions.surface != VK_NULL_HANDLE)
    {
        deviceExtensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    }

    if (!checkDeviceExtensionSupport(physicalDevice, deviceExtensions))
    {
        throw std::runtime_error("[Device] Selected GPU does not support all required device extensions!");
    }

    // Create queues in selected queue family indices
    std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;

    for (auto &family : queueFamilies)
    {
        if (!family.priorities.empty())
        {
            VkDeviceQueueCreateInfo queueCreateInfo{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
            queueCreateInfo.queueFamilyIndex = family.index;
            queueCreateInfo.queueCount = static_cast<uint32_t>(family.priorities.size());
            queueCreateInfo.pQueuePriorities = family.priorities.data();
            queueCreateInfos.push_back(queueCreateInfo);
        }
    }

    VkDeviceCreateInfo deviceCreateInfo{};
    deviceCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    deviceCreateInfo.pQueueCreateInfos = queueCreateInfos.data();
    deviceCreateInfo.queueCreateInfoCount = static_cast<uint32_t>(queueCreateInfos.size());
    deviceCreateInfo.pEnabledFeatures = VK_NULL_HANDLE;
    deviceCreateInfo.enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size());
    deviceCreateInfo.ppEnabledExtensionNames = deviceExtensions.data();
    deviceCreateInfo.pNext = &physDevFeaturesSelected.v10;

    GSGE_CHECK_RESULT(vkCreateDevice(physicalDevice, &deviceCreateInfo, nullptr, &device));
    GSGE_DEBUGGER_SET_DEVICE(device);
    SPDLOG_TRACE("[Device] Created");
}

void Device::createQueues()
{
    for (auto &family : queueFamilies)
    {
        std::vector<bool> namedQueues(family.priorities.size(), false);
        for (auto &queue : family.queues)
        {
            vkGetDeviceQueue(device, family.index, queue.index, queue.handle);
            if (!namedQueues[queue.index])
            {
                GSGE_DEBUGGER_SET_OBJECT_NAME(*queue.handle, queue.name);
                namedQueues[queue.index] = true;
            }
        }
    }

    // presenQueue = graphicsQueue only when the device has support for presentation and shares the same queue with graphics
    if (presentQueueFamilyIdx != VK_QUEUE_FAMILY_IGNORED && presentQueueFamilyIdx == graphicsQueueFamilyIdx)
    {
        presentQueue = graphicsQueue;
    }

    SPDLOG_TRACE("[Device queues] Created");
}

void Device::selectPhysicalDevFeatures()
{
    // TODO: Stupid idea. All available features are enabled. Be more selective.
    physDevFeaturesSelected = physDevFeaturesAvailable;
    physDevFeaturesSelected.v10.pNext = &physDevFeaturesSelected.v11;
    physDevFeaturesSelected.v11.pNext = &physDevFeaturesSelected.v12;
    physDevFeaturesSelected.v12.pNext = &physDevFeaturesSelected.v13;
    physDevFeaturesSelected.v13.pNext = nullptr;
    physDevFeaturesSelected.v10.features.robustBufferAccess = VK_FALSE;
}
