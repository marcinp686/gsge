#pragma once
#include <stdexcept>
#include <memory>
#include <vector>

#include <vulkan/vulkan.h>
#include <GLFW/glfw3.h>

#include "window.h"
#include "instance.h"
#include "core/tools.h"

class Surface
{
  public:
    Surface(std::shared_ptr<Instance> &instance, std::shared_ptr<Window> &window);
    Surface(const Surface &) = delete;
    Surface &operator=(const Surface &) = delete;
    ~Surface();

    void queryCapabilities(VkPhysicalDevice physicalDevice);
    void enumerateFormats(VkPhysicalDevice physicalDevice);
    void enumeratePresentModes(VkPhysicalDevice physicalDevice);
    bool isCurrentExtentZero() const;

    VkSurfaceCapabilitiesKHR getCapabilities() const;
    const std::vector<VkSurfaceFormatKHR> &getFormats() const;
    const std::vector<VkPresentModeKHR> &getPresentModes() const;

    inline operator VkSurfaceKHR() const
    {
        return surface;
    }

  private:
    VkSurfaceKHR surface{VK_NULL_HANDLE};

    VkSurfaceCapabilitiesKHR capabilities{};
    std::vector<VkSurfaceFormatKHR> formats{};
    std::vector<VkPresentModeKHR> presentModes{};
    std::shared_ptr<Window> window{nullptr};
    std::shared_ptr<Instance> instance{nullptr};

    GSGE_DEBUGGER_INSTANCE_DECL;
};
