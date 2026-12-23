/*********************************************************************
 * @file   swapchain.cpp
 * @brief  Swapchain class implementation
 *
 * @author Marcin Plichta
 * @date   May 2023
 *********************************************************************/

#include "swapchain.h"

namespace // Helper functions to display formats and presentation modes
{
[[maybe_unused]] const char *presentModeToString(VkPresentModeKHR mode)
{
    switch (mode)
    {
    case VK_PRESENT_MODE_IMMEDIATE_KHR:
        return "IMMEDIATE (VSync OFF)";
    case VK_PRESENT_MODE_MAILBOX_KHR:
        return "MAILBOX";
    case VK_PRESENT_MODE_FIFO_KHR:
        return "FIFO (VSync ON)";
    case VK_PRESENT_MODE_FIFO_RELAXED_KHR:
        return "FIFO_RELAXED";
    default:
        return "OTHER";
    }
}

[[maybe_unused]] const char *vkFormatToString(VkFormat format)
{
    switch (format)
    {
    case VK_FORMAT_B8G8R8A8_SRGB:
        return "B8G8R8A8_SRGB";
    case VK_FORMAT_B8G8R8A8_UNORM:
        return "B8G8R8A8_UNORM";
    case VK_FORMAT_R8G8B8A8_SRGB:
        return "R8G8B8A8_SRGB";
    case VK_FORMAT_R8G8B8A8_UNORM:
        return "R8G8B8A8_UNORM";
    case VK_FORMAT_A2B10G10R10_UNORM_PACK32:
        return "A2B10G10R10_UNORM";
    case VK_FORMAT_R16G16B16A16_SFLOAT:
        return "R16G16B16A16_SFLOAT";
    default:
        return "OTHER";
    }
}
} // namespace

Swapchain::Swapchain(std::shared_ptr<Device> &device, std::shared_ptr<Window> &window, std::shared_ptr<Surface> &surface)
    : device(device), window(window), surface(surface)
{
    surface->queryCapabilities(device->getPhysicalDeviceHandle());
    surface->enumerateFormats(device->getPhysicalDeviceHandle());
    surface->enumeratePresentModes(device->getPhysicalDeviceHandle());

    createSwapchain();
    initializeSwapchainImages();
}

Swapchain::~Swapchain()
{
    for (auto imageView : imageViews)
    {
        vkDestroyImageView(*device, imageView, nullptr);
    }

    vkDestroySwapchainKHR(*device, swapchain, nullptr);

    SPDLOG_TRACE("[Swapchain] Destroyed");
}

void Swapchain::initializeSwapchainImages()
{
    uint32_t imgCount = static_cast<uint32_t>(images.size());

    GSGE_CHECK_RESULT(vkGetSwapchainImagesKHR(*device, swapchain, &imgCount, images.data()));

    GSGE_DEBUGGER_SET_INDEXED_OBJECT_NAME(images, "Singlesample image");
    SPDLOG_TRACE("[Swapchain / Images] Created");

    for (size_t i = 0; i < images.size(); i++)
    {
        imageViews[i] = createImageView(images[i], imageFormat, VK_IMAGE_ASPECT_COLOR_BIT);
    }

    GSGE_DEBUGGER_SET_INDEXED_OBJECT_NAME(imageViews, "Singlesample image view");
    SPDLOG_TRACE("[Swapchain / Image views] Created");
}

void Swapchain::createSwapchain()
{
    uint32_t colorImageCount{0};

    VkSurfaceFormatKHR surfaceFormat = chooseSwapSurfaceFormat();
    VkPresentModeKHR presentMode = chooseSwapPresentMode();
    VkExtent2D swapExtent = chooseSwapExtent();

    colorImageCount = surface->getCapabilities().minImageCount + 1;
    if (surface->getCapabilities().maxImageCount > 0 && colorImageCount > surface->getCapabilities().maxImageCount)
    {
        colorImageCount = surface->getCapabilities().maxImageCount;
    }

    std::vector<uint32_t> qFamilyIndices = {device->getPresentQueueFamilyIdx()};

    // If graphics and present queues are different, then swapchain must let images be shared between queues
    if (device->getGraphicsQueueFamilyIdx() != device->getPresentQueueFamilyIdx())
        qFamilyIndices.push_back(device->getGraphicsQueueFamilyIdx());

    VkSwapchainCreateInfoKHR createInfo{
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface = *surface,
        .minImageCount = colorImageCount,
        .imageFormat = surfaceFormat.format,
        .imageColorSpace = surfaceFormat.colorSpace,
        .imageExtent = swapExtent,
        .imageArrayLayers = 1,
        .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
        .imageSharingMode = qFamilyIndices.size() == 1 ? VK_SHARING_MODE_EXCLUSIVE : VK_SHARING_MODE_CONCURRENT,
        .queueFamilyIndexCount = static_cast<uint32_t>(qFamilyIndices.size()),
        .pQueueFamilyIndices = qFamilyIndices.data(),
        .preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR,
        .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        .presentMode = presentMode,
        .clipped = VK_TRUE,
        .oldSwapchain = VK_NULL_HANDLE, // TODO: consider changing to use old swapchain
    };
    GSGE_CHECK_RESULT(vkCreateSwapchainKHR(*device, &createInfo, nullptr, &swapchain));

    images.resize(colorImageCount);
    imageViews.resize(colorImageCount);

    extent = swapExtent;
    imageFormat = surfaceFormat.format;

    const auto caps = surface->getCapabilities();
    SPDLOG_INFO(
        "[Swapchain] Created: {}x{}, images={} (min={}, max={}), format={}, sharing={}, presentMode={}", swapExtent.width,
        swapExtent.height, colorImageCount, caps.minImageCount, caps.maxImageCount, vkFormatToString(surfaceFormat.format),
        createInfo.imageSharingMode == VK_SHARING_MODE_EXCLUSIVE ? "EXCLUSIVE" : "CONCURRENT", presentModeToString(presentMode));
}

VkSurfaceFormatKHR Swapchain::chooseSwapSurfaceFormat()
{
    for (const auto &availableFormat : surface->getFormats())
    {
        if (availableFormat.format == VK_FORMAT_B8G8R8A8_SRGB && availableFormat.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
        {
            return availableFormat;
        }
    }

    return surface->getFormats()[0];
}

VkExtent2D Swapchain::chooseSwapExtent()
{
    // Get surface extent - With Win32, minImageExtent, maxImageExtent, and currentExtent must always equal the window size
    VkExtent2D currentExtent = surface->getCapabilities().currentExtent;

    // If SurfaceCapabilities.currentExtent is {0xFFFFFFFF,0xFFFFFFFF} then
    // the surface size will be determined by the extent of a swapchain targeting the surface.
    if ((currentExtent.width != 0xFFFFFFFF) && (currentExtent.height != 0xFFFFFFFF))
    {
        return currentExtent;
    }
    else
    {
        VkExtent2D actualExtent = {settings.displaySize.width, settings.displaySize.height};
        VkExtent2D minImageExtent = surface->getCapabilities().minImageExtent;
        VkExtent2D maxImageExtent = surface->getCapabilities().maxImageExtent;

        actualExtent.width = std::clamp(actualExtent.width, minImageExtent.width, maxImageExtent.width);
        actualExtent.height = std::clamp(actualExtent.height, minImageExtent.height, maxImageExtent.height);

        return actualExtent;
    }
}

VkPresentModeKHR Swapchain::chooseSwapPresentMode()
{
    const auto &modes = surface->getPresentModes();

    for (const auto &mode : modes)
    {
        if (mode == VK_PRESENT_MODE_IMMEDIATE_KHR)
        {
            SPDLOG_DEBUG("[Swapchain] Selected present mode: IMMEDIATE");
            return mode;
        }
    }

    for (const auto &mode : modes)
    {
        if (mode == VK_PRESENT_MODE_MAILBOX_KHR)
        {
            SPDLOG_DEBUG("[Swapchain] Selected present mode: MAILBOX");
            return mode;
        }
    }

    SPDLOG_INFO("[Swapchain] Selected present mode: FIFO");
    return VK_PRESENT_MODE_FIFO_KHR;
}

uint32_t Swapchain::getImageCount() const
{
    return static_cast<uint32_t>(images.size());
}

VkFormat Swapchain::getImageFormat() const
{
    return imageFormat;
}

VkImage &Swapchain::getImage(uint32_t index)
{
    return images[index];
}

VkImageView &Swapchain::getImageView(uint32_t index)
{
    return imageViews[index];
}

VkExtent2D &Swapchain::getExtent()
{
    return extent;
}

VkImageView Swapchain::createImageView(VkImage image, VkFormat format, VkImageAspectFlags aspectFlags)
{
    VkImageViewCreateInfo viewInfo{
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = format,
        .subresourceRange = {.aspectMask = aspectFlags, .baseMipLevel = 0, .levelCount = 1, .baseArrayLayer = 0, .layerCount = 1},
    };

    VkImageView imageView;
    GSGE_CHECK_RESULT(vkCreateImageView(*device, &viewInfo, nullptr, &imageView));

    return imageView;
}