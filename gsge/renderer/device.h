#pragma once
#include <stdexcept>
#include <vector>
#include <map>
#include <algorithm>

#include <cstring>
#include <string>
#include <sstream>

#include <vulkan/vulkan.h>

#pragma warning(suppress : 4275 6285 26498 26451 26800)
#include <spdlog/spdlog.h>

#include "instance.h"
// #include "surface.h"
#include "debugger.h"
#include "core/tools.h"

class Queue
{
  public:
    uint32_t index;   // Queue index in the queue family
    VkQueue *handle;  // Queue handle
    const char *name; // Name of the queue for VK_EXT_debug_utils extension purposes
};

class QueueFamily
{
  public:
    uint32_t index;                      // Queue family index
    std::vector<Queue> queues;           // Queues to be created in the queue family
    std::vector<float> priorities;       // Priorities of the queues in the queue family
    VkQueueFamilyProperties2 properties; // Properties of the queue family
    VkBool32 presentSupport;             // Does the queue family support presenting images to the surface
};

struct DeviceCreateOptions
{
    VkPhysicalDevice physicalDevice{VK_NULL_HANDLE};
    VkSurfaceKHR surface{VK_NULL_HANDLE};
    bool requireGraphics{true};
    bool requireCompute{true};
};

struct PhysicalDeviceInfo
{
    VkPhysicalDevice handle{VK_NULL_HANDLE};
    std::string name;
    uint32_t vendorID{0};
    VkPhysicalDeviceType deviceType{VK_PHYSICAL_DEVICE_TYPE_OTHER};
    uint32_t apiVersion{0};
    uint64_t maxBufferSizeMB{0};
    uint64_t totalDeviceLocalMemoryMB{0};
    bool supportsGraphics{false};
    bool supportsCompute{false};
    bool supportsTransfer{false};
    bool supportsPresent{false};
    bool supportsSwapchainExtension{false};
    bool hasDedicatedCompute{false};
    bool hasDedicatedTransfer{false};
    uint64_t score{0};
};

class Device
{
  public:
    Device(const std::shared_ptr<Instance> &instance, const DeviceCreateOptions &options = {});
    Device(const Device &) = delete;
    Device &operator=(const Device &) = delete;
    ~Device();

    static std::vector<PhysicalDeviceInfo> enumeratePhysicalDevices(const VkInstance instance,
                                                                    const DeviceCreateOptions &options = {});
    VkPhysicalDevice getPhysicalDeviceHandle() const;
    const PhysicalDeviceInfo &getDeviceInfo() const;

    uint32_t getGraphicsQueueFamilyIdx() const;
    uint32_t getTransferQueueFamilyIdx() const;
    uint32_t getPresentQueueFamilyIdx() const;
    uint32_t getComputeQueueFamilyIdx() const;

    VkQueue getGraphicsQueue() const;
    VkQueue getTransferQueue() const;
    VkQueue getComputeQueue() const;
    VkQueue getPresentQueue() const;

    bool hasGraphicsSupport() const;
    bool hasComputeSupport() const;
    bool hasPresentSupport() const;

    inline operator VkDevice()
    {
        return device;
    }

  private:
    VkDevice device{VK_NULL_HANDLE};
    uint32_t vendorID{0}; // Vendor ID of the selected physical device.

    GSGE_DEBUGGER_INSTANCE_DECL;

    std::shared_ptr<Instance> instance;
    DeviceCreateOptions createOptions{};
    PhysicalDeviceInfo selectedDeviceInfo{};
    VkPhysicalDevice physicalDevice{VK_NULL_HANDLE};

    std::vector<QueueFamily> queueFamilies;           // Vector of queue families and queues to create
    std::map<uint32_t, uint32_t> queueFamilyIdxCount; // Count of queues to create for each queue family

    void addQueueToCreate(uint32_t familyIdx, float priority, VkQueue *handle, const char *queueName);

    VkQueue graphicsQueue{VK_NULL_HANDLE}; // Queue for graphics commands
    VkQueue computeQueue{VK_NULL_HANDLE};  // Queue for compute commands
    VkQueue transferQueue{VK_NULL_HANDLE}; // Queue for transfer commands
    VkQueue presentQueue{VK_NULL_HANDLE};  // Queue for presenting images to the swapchain

    uint32_t graphicsQueueFamilyIdx{VK_QUEUE_FAMILY_IGNORED}; // Index of the graphics queue family
    uint32_t computeQueueFamilyIdx{VK_QUEUE_FAMILY_IGNORED};  // Index of the compute queue family
    uint32_t transferQueueFamilyIdx{VK_QUEUE_FAMILY_IGNORED}; // Index of the transfer queue family
    uint32_t presentQueueFamilyIdx{VK_QUEUE_FAMILY_IGNORED};  // Index of the present queue family

    struct physicalDeviceFeatures
    {
        VkPhysicalDeviceFeatures2 v10{};
        VkPhysicalDeviceVulkan11Features v11{};
        VkPhysicalDeviceVulkan12Features v12{};
        VkPhysicalDeviceVulkan13Features v13{};
    } physDevFeaturesAvailable, physDevFeaturesSelected;

    std::vector<const char *> deviceExtensions;

    static PhysicalDeviceInfo evaluatePhysicalDevice(VkPhysicalDevice dev, const DeviceCreateOptions &options);
    static bool checkDeviceExtensionSupport(VkPhysicalDevice dev, const std::vector<const char *> &requiredExtensions);

    void pickPhysicalDevice();    
    void findQueueFamilies();
    void createLogicalDevice();
    void createQueues();
    void selectPhysicalDevFeatures();
};
