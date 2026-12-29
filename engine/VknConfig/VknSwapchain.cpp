#include "include/VknSwapchain.hpp"
#include <algorithm>
#include <vector>

namespace vkn
{
    VknSwapchain::VknSwapchain(VknIdxs relIdxs, VknIdxs absIdxs)
        : VknObject(relIdxs, absIdxs)
    {
        m_instanceLock = this;
    }

    void VknSwapchain::setImageCount()
    {
        if (!m_setSurface)
            throw std::runtime_error("Can't set swapchain image count until surface is added.");
        if (m_filedCreateInfo)
            throw std::runtime_error("Trying to configure swapchain after create info already filed.");
        if (m_setImageCount)
            throw std::runtime_error("Already set swapchain image count.");
        VkSurfaceCapabilitiesKHR capabilities{};
        vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
            s_engine->getObject<VkPhysicalDevice>(m_absIdxs),
            s_engine->getObject<VkSurfaceKHR>(m_surfaceIdx.value()),
            &capabilities);
        s_maxFramesInFlight = std::max(2u, capabilities.minImageCount);
        if (capabilities.maxImageCount > 0) // 0 means there is no maximum
            s_maxFramesInFlight = std::min(s_maxFramesInFlight, capabilities.maxImageCount);
        m_setImageCount = true;
    }

    // Desktop surfaces usually offer BGRA. Many Android surfaces only offer RGBA.
    void VknSwapchain::chooseSurfaceFormat()
    {
        VkPhysicalDevice physicalDevice = s_engine->getObject<VkPhysicalDevice>(m_absIdxs);
        VkSurfaceKHR surface = s_engine->getObject<VkSurfaceKHR>(m_surfaceIdx.value());
        uint32_t count{0};
        vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &count, nullptr);
        std::vector<VkSurfaceFormatKHR> available(count);
        vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &count, available.data());
        if (count == 0)
            throw std::runtime_error("The surface offers no image formats.");

        const VkFormat preferred[]{VK_FORMAT_B8G8R8A8_SRGB, VK_FORMAT_R8G8B8A8_SRGB,
                                   VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM};
        m_surfaceFormat = available[0];
        for (VkFormat format : preferred)
            for (const VkSurfaceFormatKHR &option : available)
                if (option.format == format && option.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
                {
                    m_surfaceFormat = option;
                    m_setSurfaceFormat = true;
                    return;
                }
        m_setSurfaceFormat = true;
    }

    // Some Android surfaces only support INHERIT.
    void VknSwapchain::chooseCompositeAlpha()
    {
        VkSurfaceCapabilitiesKHR capabilities{};
        vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
            s_engine->getObject<VkPhysicalDevice>(m_absIdxs),
            s_engine->getObject<VkSurfaceKHR>(m_surfaceIdx.value()),
            &capabilities);
        if (capabilities.supportedCompositeAlpha & m_compositeAlpha)
            return;
        const VkCompositeAlphaFlagBitsKHR options[]{
            VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR,
            VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR, VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR};
        for (VkCompositeAlphaFlagBitsKHR option : options)
            if (capabilities.supportedCompositeAlpha & option)
            {
                m_compositeAlpha = option;
                return;
            }
    }

    void VknSwapchain::setImageDimensions()
    {
        if (!m_setSurface)
            throw std::runtime_error("Can't set image dimensions until surface is added.");
        if (m_filedCreateInfo)
            throw std::runtime_error("Trying to configure swapchain after create info already filed.");

        VkSurfaceCapabilitiesKHR capabilities{};

        vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
            s_engine->getObject<VkPhysicalDevice>(m_absIdxs),
            s_engine->getObject<VkSurfaceKHR>(m_surfaceIdx.value()),
            &capabilities);
        m_dimensions = {capabilities.currentExtent.width,
                        capabilities.currentExtent.height};
        m_setImageDimensions = true;

        // This check is a safeguard. The primary prevention should be in VknCycle::recoverFromSwapchainError.
        if (m_dimensions.width == 0 || m_dimensions.height == 0)
        {
            throw std::runtime_error(
                "VknSwapchain::setImageDimensions trying to set zero extent. Window likely minimized. "
                "This should have been caught by pre-checks in VknCycle::recoverFromSwapchainError.");
        }
    }

    void VknSwapchain::setSurfaceFormat(VkFormat format, VkColorSpaceKHR colorSpace)
    {
        if (m_filedCreateInfo)
            throw std::runtime_error("Trying to configure swapchain after create info already filed.");
        if (!m_setSurface)
            throw std::runtime_error("Can't set surface format until surface is added.");
        uint32_t surfaceFormatCount{0};
        VknVector<VkSurfaceFormatKHR> surfaceFormats{};
        vkGetPhysicalDeviceSurfaceFormatsKHR(
            s_engine->getObject<VkPhysicalDevice>(m_absIdxs),
            s_engine->getObject<VkSurfaceKHR>(m_surfaceIdx.value()),
            &surfaceFormatCount, nullptr);
        vkGetPhysicalDeviceSurfaceFormatsKHR(
            s_engine->getObject<VkPhysicalDevice>(m_absIdxs),
            s_engine->getObject<VkSurfaceKHR>(m_surfaceIdx.value()),
            &surfaceFormatCount, surfaceFormats.getData(surfaceFormatCount));
        bool formatFound{false};
        for (uint32_t i = 0; i < surfaceFormatCount; ++i)
        {
            if (surfaceFormats(i).format == format &&
                surfaceFormats(i).colorSpace == colorSpace)
            {
                formatFound = true;
                break;
            }
        }
        if (!formatFound)
            throw std::runtime_error("Surface format not found.");
        m_surfaceFormat = VkSurfaceFormatKHR{format, colorSpace};
        m_setSurfaceFormat = true;
    }

    void VknSwapchain::setNumImageLayers(uint32_t numImageLayers)
    {
        if (m_filedCreateInfo)
            throw std::runtime_error("Trying to configure swapchain after create info already filed.");
        m_numImageArrayLayers = numImageLayers;
    }

    void VknSwapchain::setUsage(VkImageUsageFlags usage)
    {
        if (m_filedCreateInfo)
            throw std::runtime_error("Trying to configure swapchain after create info already filed.");
        m_usage = usage;
    }

    void VknSwapchain::setSharingMode(VkSharingMode sharingMode)
    {
        if (m_filedCreateInfo)
            throw std::runtime_error("Trying to configure swapchain after create info already filed.");
        m_sharingMode = sharingMode;
    }

    void VknSwapchain::setPreTransform(VkSurfaceTransformFlagBitsKHR preTransform)
    {
        if (m_filedCreateInfo)
            throw std::runtime_error("Trying to configure swapchain after create info already filed.");
        m_preTransform = preTransform;
    }

    void VknSwapchain::setCompositeAlpha(VkCompositeAlphaFlagBitsKHR compositeAlpha)
    {
        if (m_filedCreateInfo)
            throw std::runtime_error("Trying to configure swapchain after create info already filed.");
        m_compositeAlpha = compositeAlpha;
    }

    void VknSwapchain::setClipped(bool clipped)
    {
        if (m_filedCreateInfo)
            throw std::runtime_error("Trying to configure swapchain after create info already filed.");
        m_clipped = clipped;
    }

    void VknSwapchain::setOldSwapchain(VkSwapchainKHR oldSwapchain)
    {
        if (m_filedCreateInfo)
            throw std::runtime_error("Trying to configure swapchain after create info already filed.");
        m_oldSwapchain = oldSwapchain;
    }

    VkSwapchainKHR *VknSwapchain::getVkSwapchain()
    {
        return &s_engine->getObject<VkSwapchainKHR>(m_absIdxs);
    }

    VkSwapchainCreateInfoKHR *VknSwapchain::fileSwapchainCreateInfo()
    {
        if (m_filedCreateInfo)
            throw std::runtime_error("Already filed swapchain create info.");
        if (!m_setSurface)
            throw std::runtime_error("Can't file swapchain create info until surface is added.");
        VkSwapchainCreateInfoKHR *ci = s_infos->fileSwapchainCreateInfo(m_relIdxs,
                                                                        &s_engine->getObject<VkSurfaceKHR>(m_surfaceIdx.value()),
                                                                        s_maxFramesInFlight, m_dimensions, m_surfaceFormat,
                                                                        m_numImageArrayLayers, m_usage, m_sharingMode,
                                                                        m_preTransform, m_compositeAlpha, m_presentMode,
                                                                        m_clipped, m_oldSwapchain);
        m_filedCreateInfo = true;
        return ci;
    }

    void VknSwapchain::createSwapchain()
    {
        if (!m_setSurface)
            this->setSurface();
        if (!m_setImageCount)
            this->setImageCount();
        if (!m_setImageDimensions)
            this->setImageDimensions();
        if (!m_setSurfaceFormat)
            this->chooseSurfaceFormat();
        this->chooseCompositeAlpha();

        if (m_createdSwapchain)
            throw std::runtime_error("Already created swapchain.");

        this->fileSwapchainCreateInfo();
        VkSwapchainCreateInfoKHR *createInfo{
            s_infos->getSwapchainCreateInfo(m_relIdxs)};
        VknResult res{
            vkCreateSwapchainKHR(s_engine->getObject<VkDevice>(m_absIdxs),
                                 createInfo, nullptr,
                                 &s_engine->getObject<VkSwapchainKHR>(m_absIdxs)),
            "Create swapchain"};

        m_createdSwapchain = true;

        if (!m_gotSwapchainImages)
            this->getSwapchainImages();
    }

    void VknSwapchain::getSwapchainImages()
    {
        if (!m_createdSwapchain)
            throw std::runtime_error("Can't get swapchain image views before creating the swapchain.");

        // The driver may create more images than were asked for, so use the real number.
        uint32_t imageCount{0};
        VknResult resCount{
            vkGetSwapchainImagesKHR(s_engine->getObject<VkDevice>(m_absIdxs),
                                    s_engine->getObject<VkSwapchainKHR>(m_absIdxs),
                                    &imageCount, VK_NULL_HANDLE),
            "Count swapchain images"};
        s_maxFramesInFlight = imageCount;
        m_vkSwapchainImages.clear();
        VknResult resImages{
            vkGetSwapchainImagesKHR(s_engine->getObject<VkDevice>(m_absIdxs),
                                    s_engine->getObject<VkSwapchainKHR>(m_absIdxs),
                                    &imageCount, m_vkSwapchainImages.getData(imageCount)),
            "Get swapchain images"};

        m_gotSwapchainImages = true;
    }

    void VknSwapchain::initializeSwapchainImageViewFromFramebuffer(VknImageView *imageView, uint32_t framebufferIdx)
    {
        if (framebufferIdx >= s_maxFramesInFlight)
            throw std::runtime_error("Trying to create too many swapchain imageviews.");

        this->setSwapchainImageViewSettings(imageView, framebufferIdx);
        this->createImageView(imageView);

        if (framebufferIdx == s_maxFramesInFlight - 1u)
        {
            m_setImageViewSettings = true;
            m_createdImageViews = true;
        }
    }

    void VknSwapchain::setSwapchainImageViewSettings(VknImageView *imageView, uint32_t framebufferIdx)
    {
        if (!m_createdSwapchain)
            throw std::runtime_error("Can't set swapchain imageview settings before creating swapchain.");
        if (m_setImageViewSettings)
            throw std::runtime_error("Already set image view settings.");

        imageView->setImage(&m_vkSwapchainImages(framebufferIdx));
        imageView->setFormat(m_surfaceFormat.format);
    }

    void VknSwapchain::createImageView(VknImageView *imageView)
    {
        if (!m_createdSwapchain)
            throw std::runtime_error("Can't create image views before creating the swapchain.");
        if (m_createdImageViews)
            throw std::runtime_error("Already created image views.");

        imageView->createImageView();
    }

    void VknSwapchain::setSurface(uint32_t surfaceIdx)
    {
        if (m_setSurface)
            throw std::runtime_error("Surface already set on swapchain.");

        m_surfaceIdx = surfaceIdx;
        m_setSurface = true;
    }

    uint32_t VknSwapchain::getNumImages()
    {
        return s_maxFramesInFlight;
    }

    void VknSwapchain::demolishSwapchain()
    {
        m_vkSwapchainImages.clear();
        vkDestroySwapchainKHR(
            s_engine->getObject<VkDevice>(m_absIdxs),
            s_engine->getObject<VkSwapchainKHR>(m_absIdxs),
            nullptr);

        m_setImageDimensions = false;
        m_setImageCount = false;

        m_gotSwapchainImages = false;
        m_setImageViewSettings = false;
        m_createdImageViews = false;

        m_filedCreateInfo = false;
        m_createdSwapchain = false;
    }

    void VknSwapchain::recreateSwapchain()
    {
        this->demolishSwapchain();
        this->createSwapchain();
    }
}
