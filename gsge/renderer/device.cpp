#include "device.h"

namespace
{
[[maybe_unused]] const char *deviceTypeToString(VkPhysicalDeviceType type)
{
    switch (type)
    {
    case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
        return "Integrated";
    case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
        return "Discrete";
    case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
        return "Virtual";
    case VK_PHYSICAL_DEVICE_TYPE_CPU:
        return "CPU";
    default:
        return "Other";
    }
}

[[maybe_unused]] std::string formatApiVersion(uint32_t apiVersion)
{
    return std::to_string(VK_API_VERSION_MAJOR(apiVersion)) + "." + std::to_string(VK_API_VERSION_MINOR(apiVersion)) + "." +
           std::to_string(VK_API_VERSION_PATCH(apiVersion));
}

[[maybe_unused]] std::string queueFlagsToString(VkQueueFlags flags)
{
    std::string out;
    auto append = [&out](const char *label) {
        if (!out.empty())
            out += ", ";
        out += label;
    };

    if ((flags & VK_QUEUE_GRAPHICS_BIT) != 0)
        append("GRAPHICS");
    if ((flags & VK_QUEUE_COMPUTE_BIT) != 0)
        append("COMPUTE");
    if ((flags & VK_QUEUE_TRANSFER_BIT) != 0)
        append("TRANSFER");
    if ((flags & VK_QUEUE_SPARSE_BINDING_BIT) != 0)
        append("SPARSE");
    if ((flags & VK_QUEUE_PROTECTED_BIT) != 0)
        append("PROTECTED");
#ifdef VK_KHR_video_decode_queue
    if ((flags & VK_QUEUE_VIDEO_DECODE_BIT_KHR) != 0)
        append("VIDEO_DECODE");
#endif
#ifdef VK_KHR_video_encode_queue
    if ((flags & VK_QUEUE_VIDEO_ENCODE_BIT_KHR) != 0)
        append("VIDEO_ENCODE");
#endif
#ifdef VK_NV_optical_flow
    if ((flags & VK_QUEUE_OPTICAL_FLOW_BIT_NV) != 0)
        append("OPTICAL_FLOW");
#endif

    return out.empty() ? "NONE" : out;
}

} // namespace

Device::Device(const std::shared_ptr<Instance> &instance, const DeviceCreateOptions &options)
    : instance(instance), createOptions(options)
{
    pickPhysicalDevice();
    selectPhysicalDevFeatures();
    findQueueFamilies();
    createLogicalDevice();
    createQueues();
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
        {
            SPDLOG_DEBUG("[Device] Missing required device extension: {}", required);
            return false;
        }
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
        throw std::runtime_error("[Device] Failed to find GPUs with Vulkan support!");
    }

    std::vector<VkPhysicalDevice> devices(deviceCount);
    GSGE_CHECK_RESULT(vkEnumeratePhysicalDevices(instance, &deviceCount, devices.data()));

    std::vector<PhysicalDeviceInfo> results;
    results.reserve(deviceCount);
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
        if ((flags & VK_QUEUE_COMPUTE_BIT) != 0 && (flags & VK_QUEUE_GRAPHICS_BIT) == 0)
            info.hasDedicatedCompute = true;
        if ((flags & VK_QUEUE_TRANSFER_BIT) != 0 && (flags & VK_QUEUE_GRAPHICS_BIT) == 0 && (flags & VK_QUEUE_COMPUTE_BIT) == 0)
            info.hasDedicatedTransfer = true;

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
    {
        SPDLOG_WARN("[Device] Skipping '{}': Vulkan API {} < required 1.3.0", info.name, formatApiVersion(info.apiVersion));
        return info; // score = 0
    }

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
    {
        SPDLOG_WARN("[Device] Skipping '{}': missing required Vulkan 1.3 feature 'synchronization2'", info.name);
        return info;
    }

    if (options.requireGraphics && (!info.supportsGraphics || !candidateFeatures.v10.features.geometryShader))
    {
        SPDLOG_WARN("[Device] Skipping '{}': missing required graphics support (graphicsQueue={}, geometryShader={})", info.name,
                    info.supportsGraphics, static_cast<bool>(candidateFeatures.v10.features.geometryShader));
        return info;
    }

    if (options.requireCompute && !info.supportsCompute)
    {
        SPDLOG_WARN("[Device] Skipping '{}': missing required compute queue family", info.name);
        return info;
    }

    if (options.surface != VK_NULL_HANDLE && (!info.supportsPresent || !info.supportsSwapchainExtension))
    {
        SPDLOG_WARN("[Device] Skipping '{}': missing surface presentation support (present={}, VK_KHR_swapchain={})", info.name,
                    info.supportsPresent, info.supportsSwapchainExtension);
        return info;
    }

    uint64_t score = 0;

    switch (info.deviceType)
    {
    case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
        score += 100000;
        break;
    case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
        score += 10000;
        break;
    case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
        score += 1000;
        break;
    default:
        score += 100;
        break;
    }

    score += std::min<uint64_t>(info.totalDeviceLocalMemoryMB, 65536ULL);
    if (info.hasDedicatedCompute)
        score += 2000;
    if (info.hasDedicatedTransfer)
        score += 1000;

    score += deviceProperties2.properties.limits.maxImageDimension2D / 16ULL;

    info.score = score;

    SPDLOG_DEBUG("[Device] Evaluated '{}': type={}, Vulkan={}, VRAM={} MB, maxBufferSize={} MB, dedCompute={}, dedTransfer={}, "
                 "present={}, score={}",
                 info.name, deviceTypeToString(info.deviceType), formatApiVersion(info.apiVersion), info.totalDeviceLocalMemoryMB,
                 info.maxBufferSizeMB, info.hasDedicatedCompute, info.hasDedicatedTransfer, info.supportsPresent, info.score);

    return info;
}

void Device::pickPhysicalDevice()
{
    const std::vector<PhysicalDeviceInfo> candidates = enumeratePhysicalDevices(*instance, createOptions);
    const bool manualSelection = (createOptions.physicalDevice != VK_NULL_HANDLE);

    // Support two methods - manual GPU selection by the user and automatic ranking
    if (manualSelection)
    {
        auto it = std::find_if(candidates.begin(), candidates.end(),
                               [this](const PhysicalDeviceInfo &c) { return c.handle == createOptions.physicalDevice; });
        if (it == candidates.end() || it->score == 0)
        {
            SPDLOG_ERROR("[Device] Requested physical device is not available or does not meet requirements!");
            throw std::runtime_error("[Device] Requested physical device is not available or does not meet requirements!");
        }
        selectedDeviceInfo = *it;
    }
    else
    {
        if (candidates.empty() || candidates.front().score == 0)
        {
            SPDLOG_ERROR("[Device] Failed to find a suitable GPU!");
            throw std::runtime_error("[Device] Failed to find a suitable GPU!");
        }
        selectedDeviceInfo = candidates.front();
    }

#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_INFO
    SPDLOG_INFO("[Device] Found {} Vulkan physical device(s)", candidates.size());
    const char *modeStr = (createOptions.surface != VK_NULL_HANDLE) ? "present" : "headless";
    const char *selectModeStr = manualSelection ? "manual" : "auto";
    for (size_t idx = 0; idx < candidates.size(); ++idx)
    {
        const auto &c = candidates[idx];
        const bool isSelected = (c.handle == selectedDeviceInfo.handle);
        if (isSelected)
        {
            SPDLOG_INFO("[Device]   [{}] {} ({}, Vulkan {}, VRAM: {} MB, score: {}) [SELECTED - {}, mode: {}]", idx, c.name,
                        deviceTypeToString(c.deviceType), formatApiVersion(c.apiVersion), c.totalDeviceLocalMemoryMB, c.score,
                        selectModeStr, modeStr);
        }
        else
        {
            SPDLOG_INFO("[Device]   [{}] {} ({}, Vulkan {}, VRAM: {} MB, score: {})", idx, c.name,
                        deviceTypeToString(c.deviceType), formatApiVersion(c.apiVersion), c.totalDeviceLocalMemoryMB, c.score);
        }
    }
#endif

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

#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_DEBUG
    SPDLOG_DEBUG("[Device] Available queue families ({}):", queueFamilies.size());
    for (const auto &family : queueFamilies)
    {
        const auto &props = family.properties.queueFamilyProperties;
        const char *presentStr =
            (createOptions.surface != VK_NULL_HANDLE) ? (family.presentSupport == VK_TRUE ? "YES" : "NO") : "N/A";
        SPDLOG_DEBUG("[Device]   Family {}: count={:<2} | flags=[{}] | present={} | timestamps={}b", family.index,
                     props.queueCount, queueFlagsToString(props.queueFlags), presentStr, props.timestampValidBits);
    }
#endif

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
            SPDLOG_TRACE("[Device] Matched dedicated Async Compute family {}", computeQueueFamilyIdx);
        }

        // Preferably find a dedicated transfer queue family that does nothing else
        if ((flags & VK_QUEUE_TRANSFER_BIT) != 0 && (flags & VK_QUEUE_GRAPHICS_BIT) == 0 && (flags & VK_QUEUE_COMPUTE_BIT) == 0 &&
            transferQueueFamilyIdx == VK_QUEUE_FAMILY_IGNORED)
        {
            transferQueueFamilyIdx = family.index;
            SPDLOG_TRACE("[Device] Matched dedicated DMA Transfer family {}", transferQueueFamilyIdx);
        }
    }

    if (createOptions.requireGraphics && graphicsQueueFamilyIdx == VK_QUEUE_FAMILY_IGNORED)
    {
        SPDLOG_ERROR("[Device] Failed to find a graphics queue family!");
        throw std::runtime_error("[Device] Failed to find a graphics queue family!");
    }

    if (graphicsQueueFamilyIdx != VK_QUEUE_FAMILY_IGNORED)
    {
        SPDLOG_TRACE("[Device] Matched Graphics family {} (presentSupport={})", graphicsQueueFamilyIdx,
                     queueFamilies[graphicsQueueFamilyIdx].presentSupport == VK_TRUE ? "YES" : "NO");
    }

    // Mix Present with Graphics only when both roles are active and the graphics queue family supports Present
    if (createOptions.surface != VK_NULL_HANDLE && graphicsQueueFamilyIdx != VK_QUEUE_FAMILY_IGNORED &&
        queueFamilies[graphicsQueueFamilyIdx].presentSupport == VK_TRUE)
    {
        presentQueueFamilyIdx = graphicsQueueFamilyIdx;
        SPDLOG_TRACE("[Device] Graphics family {} supports present - sharing family for presentation", presentQueueFamilyIdx);
    }

    // Force the Presentation family only when a surface is available
    if (createOptions.surface != VK_NULL_HANDLE && presentQueueFamilyIdx == VK_QUEUE_FAMILY_IGNORED)
    {
        SPDLOG_ERROR("[Device] Failed to find a present queue family!");
        throw std::runtime_error("[Device] Failed to find a present queue family!");
    }

    if (createOptions.surface != VK_NULL_HANDLE && graphicsQueueFamilyIdx != VK_QUEUE_FAMILY_IGNORED &&
        presentQueueFamilyIdx != graphicsQueueFamilyIdx)
    {
        SPDLOG_WARN("[Device] Graphics family {} does not support present — using separate Present family {}",
                    graphicsQueueFamilyIdx, presentQueueFamilyIdx);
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
                SPDLOG_WARN("[Device] No dedicated async compute family — falling back to family {} (shared)",
                            computeQueueFamilyIdx);
                break;
            }
        }
    }

    if (createOptions.requireCompute && computeQueueFamilyIdx == VK_QUEUE_FAMILY_IGNORED)
    {
        SPDLOG_ERROR("[Device] Failed to find a compute queue family!");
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
                SPDLOG_WARN("[Device] No pure DMA transfer family — falling back to non-graphics family {}",
                            transferQueueFamilyIdx);
                break;
            }
        }
    }

    // Transfer queue fallback is for compute also, as per API spec Graphics and Compute guarantee Transfer
    if (transferQueueFamilyIdx == VK_QUEUE_FAMILY_IGNORED)
    {
        transferQueueFamilyIdx =
            (graphicsQueueFamilyIdx != VK_QUEUE_FAMILY_IGNORED) ? graphicsQueueFamilyIdx : computeQueueFamilyIdx;
        SPDLOG_WARN("[Device] No dedicated transfer family — falling back to family {} (shared)", transferQueueFamilyIdx);
    }

    // Formatting helper function
    /* auto formatQueueIdx = [](uint32_t idx) -> std::string {
        return idx == VK_QUEUE_FAMILY_IGNORED ? "N/A" : std::to_string(idx);
    };

    SPDLOG_INFO("[Device] Queue families -> Graphics: {}, Compute: {}, Transfer: {}, Present: {}",
                formatQueueIdx(graphicsQueueFamilyIdx), formatQueueIdx(computeQueueFamilyIdx),
                formatQueueIdx(transferQueueFamilyIdx), formatQueueIdx(presentQueueFamilyIdx));*/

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
        SPDLOG_ERROR("[Device] Queue family index {} out of range (max {})!", familyIdx, queueFamilies.size());
        throw std::out_of_range("[Device] Queue family index out of range!");
    }

    auto &family = queueFamilies[familyIdx];
    const uint32_t maxQueues = family.properties.queueFamilyProperties.queueCount;

    uint32_t queueIdx = 0;
    if (family.priorities.size() < maxQueues)
    {
        queueIdx = static_cast<uint32_t>(family.priorities.size());
        family.priorities.push_back(priority);
        SPDLOG_TRACE("[Device] Assigned '{}' -> family {}, queue {} (priority {:.2f})", queueName, familyIdx, queueIdx, priority);
    }
    else
    {
        // CHANGES: Ostrzegamy o wyczerpaniu limitu sprzętowego queueCount — ta rola będzie współdzielić uchwyt VkQueue o indeksie
        // 0 (ważne dla synchronizacji wątków).
        SPDLOG_WARN("[Device] Family {} reached hardware queue limit ({}) — '{}' will share VkQueue handle at index 0", familyIdx,
                    maxQueues, queueName);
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
        SPDLOG_ERROR("[Device] Selected GPU '{}' does not support all required device extensions!", selectedDeviceInfo.name);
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

#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_DEBUG
    std::string extSummary;
    for (size_t idx = 0; idx < deviceExtensions.size(); ++idx)
    {
        if (idx > 0)
            extSummary += ", ";
        extSummary += deviceExtensions[idx];
    }
    SPDLOG_DEBUG("[Device] Creating logical device with extensions: [{}]", extSummary.empty() ? "none (headless)" : extSummary);

    std::string reqQueuesSummary;
    for (size_t idx = 0; idx < queueCreateInfos.size(); ++idx)
    {
        if (idx > 0)
            reqQueuesSummary += ", ";
        reqQueuesSummary += "family " + std::to_string(queueCreateInfos[idx].queueFamilyIndex) + " (x" +
                            std::to_string(queueCreateInfos[idx].queueCount) + ")";
    }
    SPDLOG_DEBUG("[Device] Requesting physical queues: {}", reqQueuesSummary);
#endif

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

#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_INFO
    auto findQueueIdx = [this](uint32_t familyIdx, const VkQueue *handlePtr) -> uint32_t {
        if (familyIdx == VK_QUEUE_FAMILY_IGNORED || familyIdx >= queueFamilies.size())
            return 0;
        for (const auto &q : queueFamilies[familyIdx].queues)
        {
            if (q.handle == handlePtr)
                return q.index;
        }
        return 0;
    };

    auto logRole = [&](const char *label, uint32_t familyIdx, const VkQueue *handlePtr, const char *detail) {
        if (familyIdx == VK_QUEUE_FAMILY_IGNORED)
        {
            SPDLOG_INFO("[Device]   {:<9}: N/A", label);
        }
        else
        {
            const uint32_t qIdx = (handlePtr == &presentQueue && presentQueueFamilyIdx == graphicsQueueFamilyIdx)
                                      ? findQueueIdx(graphicsQueueFamilyIdx, &graphicsQueue)
                                      : findQueueIdx(familyIdx, handlePtr);
            SPDLOG_INFO("[Device]   {:<9}: family {}, queue {} ({})", label, familyIdx, qIdx, detail);
        }
    };

    const char *graphicsDetail = "dedicated";

    const char *computeDetail = "dedicated async";
    if (computeQueueFamilyIdx != VK_QUEUE_FAMILY_IGNORED)
    {
        const VkQueueFlags cFlags = queueFamilies[computeQueueFamilyIdx].properties.queueFamilyProperties.queueFlags;
        if (computeQueue == graphicsQueue && graphicsQueue != VK_NULL_HANDLE)
            computeDetail = "shared handle with Graphics";
        else if (computeQueueFamilyIdx == graphicsQueueFamilyIdx)
            computeDetail = "shared family with Graphics, separate queue";
        else if ((cFlags & VK_QUEUE_GRAPHICS_BIT) != 0)
            computeDetail = "general-purpose family";
    }

    const char *transferDetail = "dedicated DMA";
    if (transferQueueFamilyIdx != VK_QUEUE_FAMILY_IGNORED)
    {
        const VkQueueFlags tFlags = queueFamilies[transferQueueFamilyIdx].properties.queueFamilyProperties.queueFlags;
        if (transferQueue == graphicsQueue && graphicsQueue != VK_NULL_HANDLE)
            transferDetail = "shared handle with Graphics";
        else if (transferQueue == computeQueue && computeQueue != VK_NULL_HANDLE)
            transferDetail = "shared handle with Compute";
        else if (transferQueueFamilyIdx == graphicsQueueFamilyIdx)
            transferDetail = "shared family with Graphics, separate queue";
        else if (transferQueueFamilyIdx == computeQueueFamilyIdx)
            transferDetail = "shared family with Compute, separate queue";
        else if ((tFlags & VK_QUEUE_COMPUTE_BIT) != 0)
            transferDetail = "compute+transfer family";
    }

    const char *presentDetail = "dedicated";
    if (presentQueueFamilyIdx != VK_QUEUE_FAMILY_IGNORED && presentQueueFamilyIdx == graphicsQueueFamilyIdx)
        presentDetail = "shared handle with Graphics";

    SPDLOG_INFO("[Device] Active queues:");
    logRole("Graphics", graphicsQueueFamilyIdx, &graphicsQueue, graphicsDetail);
    logRole("Compute", computeQueueFamilyIdx, &computeQueue, computeDetail);
    logRole("Transfer", transferQueueFamilyIdx, &transferQueue, transferDetail);
    logRole("Present", presentQueueFamilyIdx, &presentQueue, presentDetail);
#endif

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
