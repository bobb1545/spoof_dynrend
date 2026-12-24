/*
 * VK_LAYER_SPOOF_DYNREND
 *
 * Vulkan implicit layer for testing fallback rendering paths.
 * Spoofs an older Vulkan API version and hides dynamic rendering
 * extensions/features so that an application can be exercised on
 * its compatibility code paths without access to legacy hardware.
 *
 * License: Apache 2.0
 */

#include <vulkan/vulkan.h>
#include <vulkan/vk_layer.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#  define VK_LAYER_EXPORT __declspec(dllexport)
#else
#  define VK_LAYER_EXPORT __attribute__((visibility("default")))
#endif

#define LAYER_NAME "VK_LAYER_SPOOF_DYNREND"

/*
 * Adjust this single constant to test different driver levels.
 * Note: VK_MAKE_API_VERSION is available since Vulkan 1.2.140 headers;
 * if you target older headers, use VK_MAKE_VERSION instead.
 */
#define SPOOF_API_VERSION VK_MAKE_API_VERSION(0, 1, 2, 0)

typedef struct InstanceState {
    VkInstance instance;
    PFN_vkGetInstanceProcAddr               pfnNextGetInstanceProcAddr;
    PFN_GetPhysicalDeviceProcAddr           pfnNextGetPhysicalDeviceProcAddr;
    PFN_vkGetDeviceProcAddr                 pfnNextGetDeviceProcAddr;
    PFN_vkEnumerateDeviceExtensionProperties pfnNextEnumerateDeviceExtensionProperties;
    PFN_vkGetPhysicalDeviceProperties       pfnNextGetPhysicalDeviceProperties;
    PFN_vkGetPhysicalDeviceProperties2      pfnNextGetPhysicalDeviceProperties2;
    PFN_vkGetPhysicalDeviceFeatures2        pfnNextGetPhysicalDeviceFeatures2;
    struct InstanceState* next;
} InstanceState;

static InstanceState* g_instances = NULL;

static InstanceState* find_instance(VkInstance instance)
{
    for (InstanceState* s = g_instances; s != NULL; s = s->next) {
        if (s->instance == instance)
            return s;
    }
    return NULL;
}

static InstanceState* add_instance(VkInstance instance)
{
    InstanceState* s = (InstanceState*)calloc(1, sizeof(InstanceState));
    if (s == NULL)
        return NULL;
    s->instance = instance;
    s->next = g_instances;
    g_instances = s;
    return s;
}

static void remove_instance(VkInstance instance)
{
    InstanceState** pp = &g_instances;
    while (*pp != NULL) {
        if ((*pp)->instance == instance) {
            InstanceState* victim = *pp;
            *pp = victim->next;
            free(victim);
            return;
        }
        pp = &(*pp)->next;
    }
}

static bool is_spoofed_extension(const char* name)
{
    if (name == NULL)
        return false;

    return strcmp(name, "VK_KHR_dynamic_rendering") == 0 ||
           strcmp(name, "VK_KHR_dynamic_rendering_local_read") == 0 ||
           strcmp(name, "VK_EXT_dynamic_rendering_unused_attachments") == 0;
}

VK_LAYER_EXPORT VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL
vkGetInstanceProcAddr(VkInstance instance, const char* pName);

VK_LAYER_EXPORT VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL
vkGetPhysicalDeviceProcAddr(VkInstance instance, const char* pName);

VK_LAYER_EXPORT VKAPI_ATTR VkResult VKAPI_CALL
vkNegotiateLoaderLayerInterfaceVersion(VkNegotiateLayerInterface* pVersionStruct);

VKAPI_ATTR VkResult VKAPI_CALL
spoof_EnumerateInstanceVersion(uint32_t* pApiVersion)
{
    if (pApiVersion == NULL)
        return VK_ERROR_INITIALIZATION_FAILED;

    *pApiVersion = SPOOF_API_VERSION;
    return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL
spoof_EnumerateDeviceExtensionProperties(VkPhysicalDevice physicalDevice,
                                         const char* pLayerName,
                                         uint32_t* pPropertyCount,
                                         VkExtensionProperties* pProperties)
{
    if (pPropertyCount == NULL)
        return VK_ERROR_INITIALIZATION_FAILED;

    if (pLayerName != NULL && strcmp(pLayerName, LAYER_NAME) == 0) {
        *pPropertyCount = 0;
        return VK_SUCCESS;
    }

    InstanceState* st = g_instances;
    if (st == NULL || st->pfnNextEnumerateDeviceExtensionProperties == NULL)
        return VK_ERROR_INITIALIZATION_FAILED;

    VkResult res = st->pfnNextEnumerateDeviceExtensionProperties(
        physicalDevice, pLayerName, pPropertyCount, pProperties);

    if (pProperties == NULL)
        return res;

    if (res != VK_SUCCESS && res != VK_INCOMPLETE)
        return res;

    uint32_t writeIdx = 0;
    for (uint32_t i = 0; i < *pPropertyCount; ++i) {
        if (!is_spoofed_extension(pProperties[i].extensionName)) {
            if (writeIdx != i)
                pProperties[writeIdx] = pProperties[i];
            ++writeIdx;
        }
    }

    *pPropertyCount = writeIdx;
    return res;
}

VKAPI_ATTR void VKAPI_CALL
spoof_GetPhysicalDeviceProperties(VkPhysicalDevice physicalDevice,
                                  VkPhysicalDeviceProperties* pProperties)
{
    if (pProperties == NULL)
        return;

    InstanceState* st = g_instances;
    if (st == NULL || st->pfnNextGetPhysicalDeviceProperties == NULL)
        return;

    st->pfnNextGetPhysicalDeviceProperties(physicalDevice, pProperties);

    if (pProperties->apiVersion > SPOOF_API_VERSION)
        pProperties->apiVersion = SPOOF_API_VERSION;
}

VKAPI_ATTR void VKAPI_CALL
spoof_GetPhysicalDeviceProperties2(VkPhysicalDevice physicalDevice,
                                   VkPhysicalDeviceProperties2* pProperties)
{
    if (pProperties == NULL)
        return;

    InstanceState* st = g_instances;
    if (st == NULL || st->pfnNextGetPhysicalDeviceProperties2 == NULL)
        return;

    st->pfnNextGetPhysicalDeviceProperties2(physicalDevice, pProperties);

    if (pProperties->properties.apiVersion > SPOOF_API_VERSION)
        pProperties->properties.apiVersion = SPOOF_API_VERSION;
}

VKAPI_ATTR void VKAPI_CALL
spoof_GetPhysicalDeviceFeatures2(VkPhysicalDevice physicalDevice,
                                 VkPhysicalDeviceFeatures2* pFeatures)
{
    if (pFeatures == NULL)
        return;

    InstanceState* st = g_instances;
    if (st == NULL || st->pfnNextGetPhysicalDeviceFeatures2 == NULL)
        return;

    st->pfnNextGetPhysicalDeviceFeatures2(physicalDevice, pFeatures);

    VkBaseOutStructure* pNext = (VkBaseOutStructure*)pFeatures->pNext;
    while (pNext != NULL) {
        switch (pNext->sType) {
        case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES:
            ((VkPhysicalDeviceDynamicRenderingFeatures*)pNext)->dynamicRendering = VK_FALSE;
            break;

        case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES:
            ((VkPhysicalDeviceVulkan13Features*)pNext)->dynamicRendering = VK_FALSE;
            break;

#if defined(VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_LOCAL_READ_FEATURES_KHR)
        case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_LOCAL_READ_FEATURES_KHR:
            ((VkPhysicalDeviceDynamicRenderingLocalReadFeaturesKHR*)pNext)
                ->dynamicRenderingLocalRead = VK_FALSE;
            break;
#endif

#if defined(VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_UNUSED_ATTACHMENTS_FEATURES_EXT)
        case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_UNUSED_ATTACHMENTS_FEATURES_EXT:
            ((VkPhysicalDeviceDynamicRenderingUnusedAttachmentsFeaturesEXT*)pNext)
                ->dynamicRenderingUnusedAttachments = VK_FALSE;
            break;
#endif

        default:
            break;
        }

        pNext = pNext->pNext;
    }
}

VKAPI_ATTR VkResult VKAPI_CALL
spoof_CreateInstance(const VkInstanceCreateInfo* pCreateInfo,
                     const VkAllocationCallbacks* pAllocator,
                     VkInstance* pInstance)
{
    if (pCreateInfo == NULL || pInstance == NULL)
        return VK_ERROR_INITIALIZATION_FAILED;

    if (pCreateInfo->pApplicationInfo != NULL &&
        pCreateInfo->pApplicationInfo->apiVersion != 0 &&
        pCreateInfo->pApplicationInfo->apiVersion > SPOOF_API_VERSION) {
        fprintf(stderr,
                "[%s] vkCreateInstance: application requests apiVersion 0x%x "
                "but layer spoofs 0x%x; this will likely fail in the next layer\n",
                LAYER_NAME,
                pCreateInfo->pApplicationInfo->apiVersion,
                SPOOF_API_VERSION);
    }

    VkLayerInstanceCreateInfo* chainInfo =
        (VkLayerInstanceCreateInfo*)pCreateInfo->pNext;

    while (chainInfo != NULL &&
           !(chainInfo->sType == VK_STRUCTURE_TYPE_LOADER_INSTANCE_CREATE_INFO &&
             chainInfo->function == VK_LAYER_LINK_INFO)) {
        chainInfo = (VkLayerInstanceCreateInfo*)chainInfo->pNext;
    }

    if (chainInfo == NULL || chainInfo->u.pLayerInfo == NULL)
        return VK_ERROR_INITIALIZATION_FAILED;

    PFN_vkGetInstanceProcAddr nextGIPA =
        chainInfo->u.pLayerInfo->pfnNextGetInstanceProcAddr;
    PFN_GetPhysicalDeviceProcAddr nextGPDPA =
        chainInfo->u.pLayerInfo->pfnNextGetPhysicalDeviceProcAddr;

    if (nextGIPA == NULL)
        return VK_ERROR_INITIALIZATION_FAILED;

    chainInfo->u.pLayerInfo = chainInfo->u.pLayerInfo->pNext;

    PFN_vkCreateInstance pfnCreateInstance =
        (PFN_vkCreateInstance)nextGIPA(NULL, "vkCreateInstance");

    if (pfnCreateInstance == NULL)
        return VK_ERROR_INITIALIZATION_FAILED;

    VkResult res = pfnCreateInstance(pCreateInfo, pAllocator, pInstance);
    if (res != VK_SUCCESS)
        return res;

    InstanceState* st = add_instance(*pInstance);
    if (st == NULL) {
        PFN_vkDestroyInstance pfnDestroy =
            (PFN_vkDestroyInstance)nextGIPA(*pInstance, "vkDestroyInstance");
        if (pfnDestroy != NULL)
            pfnDestroy(*pInstance, pAllocator);
        *pInstance = VK_NULL_HANDLE;
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }

    st->pfnNextGetInstanceProcAddr = nextGIPA;
    st->pfnNextGetPhysicalDeviceProcAddr = nextGPDPA;
    st->pfnNextGetDeviceProcAddr =
        (PFN_vkGetDeviceProcAddr)nextGIPA(*pInstance, "vkGetDeviceProcAddr");
    st->pfnNextEnumerateDeviceExtensionProperties =
        (PFN_vkEnumerateDeviceExtensionProperties)
            nextGIPA(*pInstance, "vkEnumerateDeviceExtensionProperties");
    st->pfnNextGetPhysicalDeviceProperties =
        (PFN_vkGetPhysicalDeviceProperties)
            nextGIPA(*pInstance, "vkGetPhysicalDeviceProperties");
    st->pfnNextGetPhysicalDeviceProperties2 =
        (PFN_vkGetPhysicalDeviceProperties2)
            nextGIPA(*pInstance, "vkGetPhysicalDeviceProperties2");
    st->pfnNextGetPhysicalDeviceFeatures2 =
        (PFN_vkGetPhysicalDeviceFeatures2)
            nextGIPA(*pInstance, "vkGetPhysicalDeviceFeatures2");

    if (st->pfnNextGetPhysicalDeviceProcAddr == NULL) {
        st->pfnNextGetPhysicalDeviceProcAddr =
            (PFN_GetPhysicalDeviceProcAddr)
                nextGIPA(*pInstance, "vkGetPhysicalDeviceProcAddr");
    }

    if (st->pfnNextGetDeviceProcAddr == NULL)
        fprintf(stderr, "[%s] next vkGetDeviceProcAddr is NULL\n", LAYER_NAME);
    if (st->pfnNextEnumerateDeviceExtensionProperties == NULL)
        fprintf(stderr, "[%s] next vkEnumerateDeviceExtensionProperties is NULL\n", LAYER_NAME);
    if (st->pfnNextGetPhysicalDeviceProperties == NULL)
        fprintf(stderr, "[%s] next vkGetPhysicalDeviceProperties is NULL\n", LAYER_NAME);
    if (st->pfnNextGetPhysicalDeviceProperties2 == NULL)
        fprintf(stderr, "[%s] next vkGetPhysicalDeviceProperties2 is NULL\n", LAYER_NAME);
    if (st->pfnNextGetPhysicalDeviceFeatures2 == NULL)
        fprintf(stderr, "[%s] next vkGetPhysicalDeviceFeatures2 is NULL\n", LAYER_NAME);

    return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL
spoof_DestroyInstance(VkInstance instance, const VkAllocationCallbacks* pAllocator)
{
    InstanceState* st = find_instance(instance);
    if (st == NULL)
        return VK_ERROR_INITIALIZATION_FAILED;

    PFN_vkDestroyInstance pfnDestroyInstance =
        (PFN_vkDestroyInstance)st->pfnNextGetInstanceProcAddr(instance, "vkDestroyInstance");

    if (pfnDestroyInstance == NULL)
        return VK_ERROR_INITIALIZATION_FAILED;

    pfnDestroyInstance(instance, pAllocator);
    remove_instance(instance);
    return VK_SUCCESS;
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL
spoof_GetPhysicalDeviceProcAddr(VkInstance instance, const char* pName)
{
    if (pName == NULL)
        return NULL;

    if (strcmp(pName, "vkEnumerateDeviceExtensionProperties") == 0)
        return (PFN_vkVoidFunction)spoof_EnumerateDeviceExtensionProperties;

    if (strcmp(pName, "vkGetPhysicalDeviceProperties") == 0)
        return (PFN_vkVoidFunction)spoof_GetPhysicalDeviceProperties;

    if (strcmp(pName, "vkGetPhysicalDeviceProperties2") == 0 ||
        strcmp(pName, "vkGetPhysicalDeviceProperties2KHR") == 0)
        return (PFN_vkVoidFunction)spoof_GetPhysicalDeviceProperties2;

    if (strcmp(pName, "vkGetPhysicalDeviceFeatures2") == 0 ||
        strcmp(pName, "vkGetPhysicalDeviceFeatures2KHR") == 0)
        return (PFN_vkVoidFunction)spoof_GetPhysicalDeviceFeatures2;

    InstanceState* st = find_instance(instance);
    if (st != NULL && st->pfnNextGetPhysicalDeviceProcAddr != NULL)
        return st->pfnNextGetPhysicalDeviceProcAddr(instance, pName);

    return NULL;
}

VK_LAYER_EXPORT VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL
vkGetInstanceProcAddr(VkInstance instance, const char* pName)
{
    if (pName == NULL)
        return NULL;

    if (strcmp(pName, "vkCreateInstance") == 0)
        return (PFN_vkVoidFunction)spoof_CreateInstance;

    if (strcmp(pName, "vkEnumerateInstanceVersion") == 0)
        return (PFN_vkVoidFunction)spoof_EnumerateInstanceVersion;

    if (strcmp(pName, "vkGetInstanceProcAddr") == 0)
        return (PFN_vkVoidFunction)vkGetInstanceProcAddr;

    if (strcmp(pName, "vkNegotiateLoaderLayerInterfaceVersion") == 0)
        return (PFN_vkVoidFunction)vkNegotiateLoaderLayerInterfaceVersion;

    if (instance == VK_NULL_HANDLE)
        return NULL;

    if (strcmp(pName, "vkDestroyInstance") == 0)
        return (PFN_vkVoidFunction)spoof_DestroyInstance;

    if (strcmp(pName, "vkEnumerateDeviceExtensionProperties") == 0)
        return (PFN_vkVoidFunction)spoof_EnumerateDeviceExtensionProperties;

    if (strcmp(pName, "vkGetPhysicalDeviceProperties") == 0)
        return (PFN_vkVoidFunction)spoof_GetPhysicalDeviceProperties;

    if (strcmp(pName, "vkGetPhysicalDeviceProperties2") == 0 ||
        strcmp(pName, "vkGetPhysicalDeviceProperties2KHR") == 0)
        return (PFN_vkVoidFunction)spoof_GetPhysicalDeviceProperties2;

    if (strcmp(pName, "vkGetPhysicalDeviceFeatures2") == 0 ||
        strcmp(pName, "vkGetPhysicalDeviceFeatures2KHR") == 0)
        return (PFN_vkVoidFunction)spoof_GetPhysicalDeviceFeatures2;

    if (strcmp(pName, "vkGetPhysicalDeviceProcAddr") == 0)
        return (PFN_vkVoidFunction)vkGetPhysicalDeviceProcAddr;

    InstanceState* st = find_instance(instance);
    if (st != NULL && st->pfnNextGetInstanceProcAddr != NULL)
        return st->pfnNextGetInstanceProcAddr(instance, pName);

    return NULL;
}

VK_LAYER_EXPORT VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL
vkGetPhysicalDeviceProcAddr(VkInstance instance, const char* pName)
{
    return spoof_GetPhysicalDeviceProcAddr(instance, pName);
}

VK_LAYER_EXPORT VKAPI_ATTR VkResult VKAPI_CALL
vkNegotiateLoaderLayerInterfaceVersion(VkNegotiateLayerInterface* pVersionStruct)
{
    if (pVersionStruct == NULL ||
        pVersionStruct->sType != LAYER_NEGOTIATE_INTERFACE_STRUCT)
        return VK_ERROR_INITIALIZATION_FAILED;

    if (pVersionStruct->loaderLayerInterfaceVersion > 2)
        pVersionStruct->loaderLayerInterfaceVersion = 2;

    pVersionStruct->pfnGetInstanceProcAddr = vkGetInstanceProcAddr;
    pVersionStruct->pfnGetDeviceProcAddr = NULL;
    if (pVersionStruct->loaderLayerInterfaceVersion >= 2)
        pVersionStruct->pfnGetPhysicalDeviceProcAddr = vkGetPhysicalDeviceProcAddr;
    else
        pVersionStruct->pfnGetPhysicalDeviceProcAddr = NULL;

    return VK_SUCCESS;
}
