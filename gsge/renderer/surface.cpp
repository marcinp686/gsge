#include "surface.h"

Surface::Surface(std::shared_ptr<Instance> &instance, std::shared_ptr<Window> &window) : instance(instance), window(window)
{
    GSGE_CHECK_RESULT(glfwCreateWindowSurface(*instance, *window, nullptr, &surface));
    SPDLOG_TRACE("[Surface] Created");
}

Surface::~Surface()
{
    vkDestroySurfaceKHR(*instance, surface, nullptr);

    SPDLOG_TRACE("[Surface] Destroyed");
}

void Surface::queryCapabilities(VkPhysicalDevice physicalDevice)
{
    GSGE_CHECK_RESULT(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, surface, &capabilities));
}

void Surface::enumerateFormats(VkPhysicalDevice physicalDevice)
{
    uint32_t formatCount{0};
    GSGE_CHECK_RESULT(vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatCount, nullptr));

    formats.clear();
    if (formatCount != 0)
    {
        formats.resize(formatCount);
        GSGE_CHECK_RESULT(vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatCount, formats.data()));
        SPDLOG_TRACE("[Surface] Found {} formats.", formats.size());
    }
    else
    {
        SPDLOG_ERROR("[Surface] The surface returned zero formats");
    }
}

void Surface::enumeratePresentModes(VkPhysicalDevice physicalDevice)
{
    uint32_t presentModeCount{0};
    GSGE_CHECK_RESULT(vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &presentModeCount, nullptr));

    presentModes.clear();
    if (presentModeCount != 0)
    {
        presentModes.resize(presentModeCount);
        GSGE_CHECK_RESULT(
            vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &presentModeCount, presentModes.data()));
        SPDLOG_TRACE("[Surface] Found {} present modes.", presentModes.size());
    }
    else
    {
        SPDLOG_ERROR("[Surface] The device returned zero present modes.");
    }
}

bool Surface::isCurrentExtentZero() const
{
    return (capabilities.currentExtent.width == 0 || capabilities.currentExtent.height == 0);
}

VkSurfaceCapabilitiesKHR Surface::getCapabilities() const
{
    return capabilities;
}

const std::vector<VkSurfaceFormatKHR>& Surface::getFormats() const
{
    return formats;
}

const std::vector<VkPresentModeKHR> &Surface::getPresentModes() const
{
    return presentModes;
}