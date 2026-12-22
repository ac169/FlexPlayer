/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "fl_vulkan_loader.h"
#include <dlfcn.h>
#include <pthread.h>
#include "ijksdl/ijksdl_log.h"
/* Keep the loader resident; all renderers and subtitle contexts share it. */
static void *loader;
static int ready;
static pthread_once_t once = PTHREAD_ONCE_INIT;
PFN_vkAcquireNextImageKHR fl_vkAcquireNextImageKHR;
PFN_vkAllocateCommandBuffers fl_vkAllocateCommandBuffers;
PFN_vkAllocateDescriptorSets fl_vkAllocateDescriptorSets;
PFN_vkAllocateMemory fl_vkAllocateMemory;
PFN_vkBeginCommandBuffer fl_vkBeginCommandBuffer;
PFN_vkBindBufferMemory fl_vkBindBufferMemory;
PFN_vkBindImageMemory fl_vkBindImageMemory;
PFN_vkCmdBeginRenderPass fl_vkCmdBeginRenderPass;
PFN_vkCmdBindDescriptorSets fl_vkCmdBindDescriptorSets;
PFN_vkCmdBindPipeline fl_vkCmdBindPipeline;
PFN_vkCmdBindVertexBuffers fl_vkCmdBindVertexBuffers;
PFN_vkCmdCopyBufferToImage fl_vkCmdCopyBufferToImage;
PFN_vkCmdCopyImageToBuffer fl_vkCmdCopyImageToBuffer;
PFN_vkCmdDraw fl_vkCmdDraw;
PFN_vkCmdEndRenderPass fl_vkCmdEndRenderPass;
PFN_vkCmdPipelineBarrier fl_vkCmdPipelineBarrier;
PFN_vkCmdPushConstants fl_vkCmdPushConstants;
PFN_vkCmdSetScissor fl_vkCmdSetScissor;
PFN_vkCmdSetViewport fl_vkCmdSetViewport;
PFN_vkCreateAndroidSurfaceKHR fl_vkCreateAndroidSurfaceKHR;
PFN_vkCreateBuffer fl_vkCreateBuffer;
PFN_vkCreateCommandPool fl_vkCreateCommandPool;
PFN_vkCreateDescriptorPool fl_vkCreateDescriptorPool;
PFN_vkCreateDescriptorSetLayout fl_vkCreateDescriptorSetLayout;
PFN_vkCreateDevice fl_vkCreateDevice;
PFN_vkCreateFence fl_vkCreateFence;
PFN_vkCreateFramebuffer fl_vkCreateFramebuffer;
PFN_vkCreateGraphicsPipelines fl_vkCreateGraphicsPipelines;
PFN_vkCreateImage fl_vkCreateImage;
PFN_vkCreateImageView fl_vkCreateImageView;
PFN_vkCreateInstance fl_vkCreateInstance;
PFN_vkCreatePipelineLayout fl_vkCreatePipelineLayout;
PFN_vkCreateRenderPass fl_vkCreateRenderPass;
PFN_vkCreateSampler fl_vkCreateSampler;
PFN_vkCreateSemaphore fl_vkCreateSemaphore;
PFN_vkCreateShaderModule fl_vkCreateShaderModule;
PFN_vkCreateSwapchainKHR fl_vkCreateSwapchainKHR;
PFN_vkDestroyBuffer fl_vkDestroyBuffer;
PFN_vkDestroyCommandPool fl_vkDestroyCommandPool;
PFN_vkDestroyDescriptorPool fl_vkDestroyDescriptorPool;
PFN_vkDestroyDescriptorSetLayout fl_vkDestroyDescriptorSetLayout;
PFN_vkDestroyDevice fl_vkDestroyDevice;
PFN_vkDestroyFence fl_vkDestroyFence;
PFN_vkDestroyFramebuffer fl_vkDestroyFramebuffer;
PFN_vkDestroyImage fl_vkDestroyImage;
PFN_vkDestroyImageView fl_vkDestroyImageView;
PFN_vkDestroyInstance fl_vkDestroyInstance;
PFN_vkDestroyPipeline fl_vkDestroyPipeline;
PFN_vkDestroyPipelineLayout fl_vkDestroyPipelineLayout;
PFN_vkDestroyRenderPass fl_vkDestroyRenderPass;
PFN_vkDestroySampler fl_vkDestroySampler;
PFN_vkDestroySemaphore fl_vkDestroySemaphore;
PFN_vkDestroyShaderModule fl_vkDestroyShaderModule;
PFN_vkDestroySurfaceKHR fl_vkDestroySurfaceKHR;
PFN_vkDestroySwapchainKHR fl_vkDestroySwapchainKHR;
PFN_vkDeviceWaitIdle fl_vkDeviceWaitIdle;
PFN_vkEndCommandBuffer fl_vkEndCommandBuffer;
PFN_vkEnumerateDeviceExtensionProperties fl_vkEnumerateDeviceExtensionProperties;
PFN_vkEnumeratePhysicalDevices fl_vkEnumeratePhysicalDevices;
PFN_vkFreeDescriptorSets fl_vkFreeDescriptorSets;
PFN_vkFreeMemory fl_vkFreeMemory;
PFN_vkGetBufferMemoryRequirements fl_vkGetBufferMemoryRequirements;
PFN_vkGetDeviceProcAddr fl_vkGetDeviceProcAddr;
PFN_vkGetDeviceQueue fl_vkGetDeviceQueue;
PFN_vkGetImageMemoryRequirements fl_vkGetImageMemoryRequirements;
PFN_vkGetPhysicalDeviceMemoryProperties fl_vkGetPhysicalDeviceMemoryProperties;
PFN_vkGetPhysicalDeviceProperties fl_vkGetPhysicalDeviceProperties;
PFN_vkGetPhysicalDeviceQueueFamilyProperties fl_vkGetPhysicalDeviceQueueFamilyProperties;
PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR fl_vkGetPhysicalDeviceSurfaceCapabilitiesKHR;
PFN_vkGetPhysicalDeviceSurfaceFormatsKHR fl_vkGetPhysicalDeviceSurfaceFormatsKHR;
PFN_vkGetSwapchainImagesKHR fl_vkGetSwapchainImagesKHR;
PFN_vkMapMemory fl_vkMapMemory;
PFN_vkQueuePresentKHR fl_vkQueuePresentKHR;
PFN_vkQueueSubmit fl_vkQueueSubmit;
PFN_vkQueueWaitIdle fl_vkQueueWaitIdle;
PFN_vkResetCommandBuffer fl_vkResetCommandBuffer;
PFN_vkResetDescriptorPool fl_vkResetDescriptorPool;
PFN_vkResetFences fl_vkResetFences;
PFN_vkUnmapMemory fl_vkUnmapMemory;
PFN_vkUpdateDescriptorSets fl_vkUpdateDescriptorSets;
PFN_vkWaitForFences fl_vkWaitForFences;
static void load_vulkan(void)
{
    loader = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
    if (!loader) {
        ALOGI("FLVulkan: loader unavailable; use OpenGL ES 3\n");
        return;
    }
    fl_vkAcquireNextImageKHR = (PFN_vkAcquireNextImageKHR)dlsym(loader, "vkAcquireNextImageKHR");
    if (!fl_vkAcquireNextImageKHR) { ALOGW("FLVulkan: missing vkAcquireNextImageKHR\n"); return; }
    fl_vkAllocateCommandBuffers = (PFN_vkAllocateCommandBuffers)dlsym(loader, "vkAllocateCommandBuffers");
    if (!fl_vkAllocateCommandBuffers) { ALOGW("FLVulkan: missing vkAllocateCommandBuffers\n"); return; }
    fl_vkAllocateDescriptorSets = (PFN_vkAllocateDescriptorSets)dlsym(loader, "vkAllocateDescriptorSets");
    if (!fl_vkAllocateDescriptorSets) { ALOGW("FLVulkan: missing vkAllocateDescriptorSets\n"); return; }
    fl_vkAllocateMemory = (PFN_vkAllocateMemory)dlsym(loader, "vkAllocateMemory");
    if (!fl_vkAllocateMemory) { ALOGW("FLVulkan: missing vkAllocateMemory\n"); return; }
    fl_vkBeginCommandBuffer = (PFN_vkBeginCommandBuffer)dlsym(loader, "vkBeginCommandBuffer");
    if (!fl_vkBeginCommandBuffer) { ALOGW("FLVulkan: missing vkBeginCommandBuffer\n"); return; }
    fl_vkBindBufferMemory = (PFN_vkBindBufferMemory)dlsym(loader, "vkBindBufferMemory");
    if (!fl_vkBindBufferMemory) { ALOGW("FLVulkan: missing vkBindBufferMemory\n"); return; }
    fl_vkBindImageMemory = (PFN_vkBindImageMemory)dlsym(loader, "vkBindImageMemory");
    if (!fl_vkBindImageMemory) { ALOGW("FLVulkan: missing vkBindImageMemory\n"); return; }
    fl_vkCmdBeginRenderPass = (PFN_vkCmdBeginRenderPass)dlsym(loader, "vkCmdBeginRenderPass");
    if (!fl_vkCmdBeginRenderPass) { ALOGW("FLVulkan: missing vkCmdBeginRenderPass\n"); return; }
    fl_vkCmdBindDescriptorSets = (PFN_vkCmdBindDescriptorSets)dlsym(loader, "vkCmdBindDescriptorSets");
    if (!fl_vkCmdBindDescriptorSets) { ALOGW("FLVulkan: missing vkCmdBindDescriptorSets\n"); return; }
    fl_vkCmdBindPipeline = (PFN_vkCmdBindPipeline)dlsym(loader, "vkCmdBindPipeline");
    if (!fl_vkCmdBindPipeline) { ALOGW("FLVulkan: missing vkCmdBindPipeline\n"); return; }
    fl_vkCmdBindVertexBuffers = (PFN_vkCmdBindVertexBuffers)dlsym(loader, "vkCmdBindVertexBuffers");
    if (!fl_vkCmdBindVertexBuffers) { ALOGW("FLVulkan: missing vkCmdBindVertexBuffers\n"); return; }
    fl_vkCmdCopyBufferToImage = (PFN_vkCmdCopyBufferToImage)dlsym(loader, "vkCmdCopyBufferToImage");
    if (!fl_vkCmdCopyBufferToImage) { ALOGW("FLVulkan: missing vkCmdCopyBufferToImage\n"); return; }
    fl_vkCmdCopyImageToBuffer = (PFN_vkCmdCopyImageToBuffer)dlsym(loader, "vkCmdCopyImageToBuffer");
    if (!fl_vkCmdCopyImageToBuffer) { ALOGW("FLVulkan: missing vkCmdCopyImageToBuffer\n"); return; }
    fl_vkCmdDraw = (PFN_vkCmdDraw)dlsym(loader, "vkCmdDraw");
    if (!fl_vkCmdDraw) { ALOGW("FLVulkan: missing vkCmdDraw\n"); return; }
    fl_vkCmdEndRenderPass = (PFN_vkCmdEndRenderPass)dlsym(loader, "vkCmdEndRenderPass");
    if (!fl_vkCmdEndRenderPass) { ALOGW("FLVulkan: missing vkCmdEndRenderPass\n"); return; }
    fl_vkCmdPipelineBarrier = (PFN_vkCmdPipelineBarrier)dlsym(loader, "vkCmdPipelineBarrier");
    if (!fl_vkCmdPipelineBarrier) { ALOGW("FLVulkan: missing vkCmdPipelineBarrier\n"); return; }
    fl_vkCmdPushConstants = (PFN_vkCmdPushConstants)dlsym(loader, "vkCmdPushConstants");
    if (!fl_vkCmdPushConstants) { ALOGW("FLVulkan: missing vkCmdPushConstants\n"); return; }
    fl_vkCmdSetScissor = (PFN_vkCmdSetScissor)dlsym(loader, "vkCmdSetScissor");
    if (!fl_vkCmdSetScissor) { ALOGW("FLVulkan: missing vkCmdSetScissor\n"); return; }
    fl_vkCmdSetViewport = (PFN_vkCmdSetViewport)dlsym(loader, "vkCmdSetViewport");
    if (!fl_vkCmdSetViewport) { ALOGW("FLVulkan: missing vkCmdSetViewport\n"); return; }
    fl_vkCreateAndroidSurfaceKHR = (PFN_vkCreateAndroidSurfaceKHR)dlsym(loader, "vkCreateAndroidSurfaceKHR");
    if (!fl_vkCreateAndroidSurfaceKHR) { ALOGW("FLVulkan: missing vkCreateAndroidSurfaceKHR\n"); return; }
    fl_vkCreateBuffer = (PFN_vkCreateBuffer)dlsym(loader, "vkCreateBuffer");
    if (!fl_vkCreateBuffer) { ALOGW("FLVulkan: missing vkCreateBuffer\n"); return; }
    fl_vkCreateCommandPool = (PFN_vkCreateCommandPool)dlsym(loader, "vkCreateCommandPool");
    if (!fl_vkCreateCommandPool) { ALOGW("FLVulkan: missing vkCreateCommandPool\n"); return; }
    fl_vkCreateDescriptorPool = (PFN_vkCreateDescriptorPool)dlsym(loader, "vkCreateDescriptorPool");
    if (!fl_vkCreateDescriptorPool) { ALOGW("FLVulkan: missing vkCreateDescriptorPool\n"); return; }
    fl_vkCreateDescriptorSetLayout = (PFN_vkCreateDescriptorSetLayout)dlsym(loader, "vkCreateDescriptorSetLayout");
    if (!fl_vkCreateDescriptorSetLayout) { ALOGW("FLVulkan: missing vkCreateDescriptorSetLayout\n"); return; }
    fl_vkCreateDevice = (PFN_vkCreateDevice)dlsym(loader, "vkCreateDevice");
    if (!fl_vkCreateDevice) { ALOGW("FLVulkan: missing vkCreateDevice\n"); return; }
    fl_vkCreateFence = (PFN_vkCreateFence)dlsym(loader, "vkCreateFence");
    if (!fl_vkCreateFence) { ALOGW("FLVulkan: missing vkCreateFence\n"); return; }
    fl_vkCreateFramebuffer = (PFN_vkCreateFramebuffer)dlsym(loader, "vkCreateFramebuffer");
    if (!fl_vkCreateFramebuffer) { ALOGW("FLVulkan: missing vkCreateFramebuffer\n"); return; }
    fl_vkCreateGraphicsPipelines = (PFN_vkCreateGraphicsPipelines)dlsym(loader, "vkCreateGraphicsPipelines");
    if (!fl_vkCreateGraphicsPipelines) { ALOGW("FLVulkan: missing vkCreateGraphicsPipelines\n"); return; }
    fl_vkCreateImage = (PFN_vkCreateImage)dlsym(loader, "vkCreateImage");
    if (!fl_vkCreateImage) { ALOGW("FLVulkan: missing vkCreateImage\n"); return; }
    fl_vkCreateImageView = (PFN_vkCreateImageView)dlsym(loader, "vkCreateImageView");
    if (!fl_vkCreateImageView) { ALOGW("FLVulkan: missing vkCreateImageView\n"); return; }
    fl_vkCreateInstance = (PFN_vkCreateInstance)dlsym(loader, "vkCreateInstance");
    if (!fl_vkCreateInstance) { ALOGW("FLVulkan: missing vkCreateInstance\n"); return; }
    fl_vkCreatePipelineLayout = (PFN_vkCreatePipelineLayout)dlsym(loader, "vkCreatePipelineLayout");
    if (!fl_vkCreatePipelineLayout) { ALOGW("FLVulkan: missing vkCreatePipelineLayout\n"); return; }
    fl_vkCreateRenderPass = (PFN_vkCreateRenderPass)dlsym(loader, "vkCreateRenderPass");
    if (!fl_vkCreateRenderPass) { ALOGW("FLVulkan: missing vkCreateRenderPass\n"); return; }
    fl_vkCreateSampler = (PFN_vkCreateSampler)dlsym(loader, "vkCreateSampler");
    if (!fl_vkCreateSampler) { ALOGW("FLVulkan: missing vkCreateSampler\n"); return; }
    fl_vkCreateSemaphore = (PFN_vkCreateSemaphore)dlsym(loader, "vkCreateSemaphore");
    if (!fl_vkCreateSemaphore) { ALOGW("FLVulkan: missing vkCreateSemaphore\n"); return; }
    fl_vkCreateShaderModule = (PFN_vkCreateShaderModule)dlsym(loader, "vkCreateShaderModule");
    if (!fl_vkCreateShaderModule) { ALOGW("FLVulkan: missing vkCreateShaderModule\n"); return; }
    fl_vkCreateSwapchainKHR = (PFN_vkCreateSwapchainKHR)dlsym(loader, "vkCreateSwapchainKHR");
    if (!fl_vkCreateSwapchainKHR) { ALOGW("FLVulkan: missing vkCreateSwapchainKHR\n"); return; }
    fl_vkDestroyBuffer = (PFN_vkDestroyBuffer)dlsym(loader, "vkDestroyBuffer");
    if (!fl_vkDestroyBuffer) { ALOGW("FLVulkan: missing vkDestroyBuffer\n"); return; }
    fl_vkDestroyCommandPool = (PFN_vkDestroyCommandPool)dlsym(loader, "vkDestroyCommandPool");
    if (!fl_vkDestroyCommandPool) { ALOGW("FLVulkan: missing vkDestroyCommandPool\n"); return; }
    fl_vkDestroyDescriptorPool = (PFN_vkDestroyDescriptorPool)dlsym(loader, "vkDestroyDescriptorPool");
    if (!fl_vkDestroyDescriptorPool) { ALOGW("FLVulkan: missing vkDestroyDescriptorPool\n"); return; }
    fl_vkDestroyDescriptorSetLayout = (PFN_vkDestroyDescriptorSetLayout)dlsym(loader, "vkDestroyDescriptorSetLayout");
    if (!fl_vkDestroyDescriptorSetLayout) { ALOGW("FLVulkan: missing vkDestroyDescriptorSetLayout\n"); return; }
    fl_vkDestroyDevice = (PFN_vkDestroyDevice)dlsym(loader, "vkDestroyDevice");
    if (!fl_vkDestroyDevice) { ALOGW("FLVulkan: missing vkDestroyDevice\n"); return; }
    fl_vkDestroyFence = (PFN_vkDestroyFence)dlsym(loader, "vkDestroyFence");
    if (!fl_vkDestroyFence) { ALOGW("FLVulkan: missing vkDestroyFence\n"); return; }
    fl_vkDestroyFramebuffer = (PFN_vkDestroyFramebuffer)dlsym(loader, "vkDestroyFramebuffer");
    if (!fl_vkDestroyFramebuffer) { ALOGW("FLVulkan: missing vkDestroyFramebuffer\n"); return; }
    fl_vkDestroyImage = (PFN_vkDestroyImage)dlsym(loader, "vkDestroyImage");
    if (!fl_vkDestroyImage) { ALOGW("FLVulkan: missing vkDestroyImage\n"); return; }
    fl_vkDestroyImageView = (PFN_vkDestroyImageView)dlsym(loader, "vkDestroyImageView");
    if (!fl_vkDestroyImageView) { ALOGW("FLVulkan: missing vkDestroyImageView\n"); return; }
    fl_vkDestroyInstance = (PFN_vkDestroyInstance)dlsym(loader, "vkDestroyInstance");
    if (!fl_vkDestroyInstance) { ALOGW("FLVulkan: missing vkDestroyInstance\n"); return; }
    fl_vkDestroyPipeline = (PFN_vkDestroyPipeline)dlsym(loader, "vkDestroyPipeline");
    if (!fl_vkDestroyPipeline) { ALOGW("FLVulkan: missing vkDestroyPipeline\n"); return; }
    fl_vkDestroyPipelineLayout = (PFN_vkDestroyPipelineLayout)dlsym(loader, "vkDestroyPipelineLayout");
    if (!fl_vkDestroyPipelineLayout) { ALOGW("FLVulkan: missing vkDestroyPipelineLayout\n"); return; }
    fl_vkDestroyRenderPass = (PFN_vkDestroyRenderPass)dlsym(loader, "vkDestroyRenderPass");
    if (!fl_vkDestroyRenderPass) { ALOGW("FLVulkan: missing vkDestroyRenderPass\n"); return; }
    fl_vkDestroySampler = (PFN_vkDestroySampler)dlsym(loader, "vkDestroySampler");
    if (!fl_vkDestroySampler) { ALOGW("FLVulkan: missing vkDestroySampler\n"); return; }
    fl_vkDestroySemaphore = (PFN_vkDestroySemaphore)dlsym(loader, "vkDestroySemaphore");
    if (!fl_vkDestroySemaphore) { ALOGW("FLVulkan: missing vkDestroySemaphore\n"); return; }
    fl_vkDestroyShaderModule = (PFN_vkDestroyShaderModule)dlsym(loader, "vkDestroyShaderModule");
    if (!fl_vkDestroyShaderModule) { ALOGW("FLVulkan: missing vkDestroyShaderModule\n"); return; }
    fl_vkDestroySurfaceKHR = (PFN_vkDestroySurfaceKHR)dlsym(loader, "vkDestroySurfaceKHR");
    if (!fl_vkDestroySurfaceKHR) { ALOGW("FLVulkan: missing vkDestroySurfaceKHR\n"); return; }
    fl_vkDestroySwapchainKHR = (PFN_vkDestroySwapchainKHR)dlsym(loader, "vkDestroySwapchainKHR");
    if (!fl_vkDestroySwapchainKHR) { ALOGW("FLVulkan: missing vkDestroySwapchainKHR\n"); return; }
    fl_vkDeviceWaitIdle = (PFN_vkDeviceWaitIdle)dlsym(loader, "vkDeviceWaitIdle");
    if (!fl_vkDeviceWaitIdle) { ALOGW("FLVulkan: missing vkDeviceWaitIdle\n"); return; }
    fl_vkEndCommandBuffer = (PFN_vkEndCommandBuffer)dlsym(loader, "vkEndCommandBuffer");
    if (!fl_vkEndCommandBuffer) { ALOGW("FLVulkan: missing vkEndCommandBuffer\n"); return; }
    fl_vkEnumerateDeviceExtensionProperties = (PFN_vkEnumerateDeviceExtensionProperties)dlsym(loader, "vkEnumerateDeviceExtensionProperties");
    if (!fl_vkEnumerateDeviceExtensionProperties) { ALOGW("FLVulkan: missing vkEnumerateDeviceExtensionProperties\n"); return; }
    fl_vkEnumeratePhysicalDevices = (PFN_vkEnumeratePhysicalDevices)dlsym(loader, "vkEnumeratePhysicalDevices");
    if (!fl_vkEnumeratePhysicalDevices) { ALOGW("FLVulkan: missing vkEnumeratePhysicalDevices\n"); return; }
    fl_vkFreeDescriptorSets = (PFN_vkFreeDescriptorSets)dlsym(loader, "vkFreeDescriptorSets");
    if (!fl_vkFreeDescriptorSets) { ALOGW("FLVulkan: missing vkFreeDescriptorSets\n"); return; }
    fl_vkFreeMemory = (PFN_vkFreeMemory)dlsym(loader, "vkFreeMemory");
    if (!fl_vkFreeMemory) { ALOGW("FLVulkan: missing vkFreeMemory\n"); return; }
    fl_vkGetBufferMemoryRequirements = (PFN_vkGetBufferMemoryRequirements)dlsym(loader, "vkGetBufferMemoryRequirements");
    if (!fl_vkGetBufferMemoryRequirements) { ALOGW("FLVulkan: missing vkGetBufferMemoryRequirements\n"); return; }
    fl_vkGetDeviceProcAddr = (PFN_vkGetDeviceProcAddr)dlsym(loader, "vkGetDeviceProcAddr");
    if (!fl_vkGetDeviceProcAddr) { ALOGW("FLVulkan: missing vkGetDeviceProcAddr\n"); return; }
    fl_vkGetDeviceQueue = (PFN_vkGetDeviceQueue)dlsym(loader, "vkGetDeviceQueue");
    if (!fl_vkGetDeviceQueue) { ALOGW("FLVulkan: missing vkGetDeviceQueue\n"); return; }
    fl_vkGetImageMemoryRequirements = (PFN_vkGetImageMemoryRequirements)dlsym(loader, "vkGetImageMemoryRequirements");
    if (!fl_vkGetImageMemoryRequirements) { ALOGW("FLVulkan: missing vkGetImageMemoryRequirements\n"); return; }
    fl_vkGetPhysicalDeviceMemoryProperties = (PFN_vkGetPhysicalDeviceMemoryProperties)dlsym(loader, "vkGetPhysicalDeviceMemoryProperties");
    if (!fl_vkGetPhysicalDeviceMemoryProperties) { ALOGW("FLVulkan: missing vkGetPhysicalDeviceMemoryProperties\n"); return; }
    fl_vkGetPhysicalDeviceProperties = (PFN_vkGetPhysicalDeviceProperties)dlsym(loader, "vkGetPhysicalDeviceProperties");
    if (!fl_vkGetPhysicalDeviceProperties) { ALOGW("FLVulkan: missing vkGetPhysicalDeviceProperties\n"); return; }
    fl_vkGetPhysicalDeviceQueueFamilyProperties = (PFN_vkGetPhysicalDeviceQueueFamilyProperties)dlsym(loader, "vkGetPhysicalDeviceQueueFamilyProperties");
    if (!fl_vkGetPhysicalDeviceQueueFamilyProperties) { ALOGW("FLVulkan: missing vkGetPhysicalDeviceQueueFamilyProperties\n"); return; }
    fl_vkGetPhysicalDeviceSurfaceCapabilitiesKHR = (PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR)dlsym(loader, "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
    if (!fl_vkGetPhysicalDeviceSurfaceCapabilitiesKHR) { ALOGW("FLVulkan: missing vkGetPhysicalDeviceSurfaceCapabilitiesKHR\n"); return; }
    fl_vkGetPhysicalDeviceSurfaceFormatsKHR = (PFN_vkGetPhysicalDeviceSurfaceFormatsKHR)dlsym(loader, "vkGetPhysicalDeviceSurfaceFormatsKHR");
    if (!fl_vkGetPhysicalDeviceSurfaceFormatsKHR) { ALOGW("FLVulkan: missing vkGetPhysicalDeviceSurfaceFormatsKHR\n"); return; }
    fl_vkGetSwapchainImagesKHR = (PFN_vkGetSwapchainImagesKHR)dlsym(loader, "vkGetSwapchainImagesKHR");
    if (!fl_vkGetSwapchainImagesKHR) { ALOGW("FLVulkan: missing vkGetSwapchainImagesKHR\n"); return; }
    fl_vkMapMemory = (PFN_vkMapMemory)dlsym(loader, "vkMapMemory");
    if (!fl_vkMapMemory) { ALOGW("FLVulkan: missing vkMapMemory\n"); return; }
    fl_vkQueuePresentKHR = (PFN_vkQueuePresentKHR)dlsym(loader, "vkQueuePresentKHR");
    if (!fl_vkQueuePresentKHR) { ALOGW("FLVulkan: missing vkQueuePresentKHR\n"); return; }
    fl_vkQueueSubmit = (PFN_vkQueueSubmit)dlsym(loader, "vkQueueSubmit");
    if (!fl_vkQueueSubmit) { ALOGW("FLVulkan: missing vkQueueSubmit\n"); return; }
    fl_vkQueueWaitIdle = (PFN_vkQueueWaitIdle)dlsym(loader, "vkQueueWaitIdle");
    if (!fl_vkQueueWaitIdle) { ALOGW("FLVulkan: missing vkQueueWaitIdle\n"); return; }
    fl_vkResetCommandBuffer = (PFN_vkResetCommandBuffer)dlsym(loader, "vkResetCommandBuffer");
    if (!fl_vkResetCommandBuffer) { ALOGW("FLVulkan: missing vkResetCommandBuffer\n"); return; }
    fl_vkResetDescriptorPool = (PFN_vkResetDescriptorPool)dlsym(loader, "vkResetDescriptorPool");
    if (!fl_vkResetDescriptorPool) { ALOGW("FLVulkan: missing vkResetDescriptorPool\n"); return; }
    fl_vkResetFences = (PFN_vkResetFences)dlsym(loader, "vkResetFences");
    if (!fl_vkResetFences) { ALOGW("FLVulkan: missing vkResetFences\n"); return; }
    fl_vkUnmapMemory = (PFN_vkUnmapMemory)dlsym(loader, "vkUnmapMemory");
    if (!fl_vkUnmapMemory) { ALOGW("FLVulkan: missing vkUnmapMemory\n"); return; }
    fl_vkUpdateDescriptorSets = (PFN_vkUpdateDescriptorSets)dlsym(loader, "vkUpdateDescriptorSets");
    if (!fl_vkUpdateDescriptorSets) { ALOGW("FLVulkan: missing vkUpdateDescriptorSets\n"); return; }
    fl_vkWaitForFences = (PFN_vkWaitForFences)dlsym(loader, "vkWaitForFences");
    if (!fl_vkWaitForFences) { ALOGW("FLVulkan: missing vkWaitForFences\n"); return; }
    ready = 1;
}
int fl_vulkan_loader_init(void)
{
    pthread_once(&once, load_vulkan);
    return ready ? 0 : -1;
}
