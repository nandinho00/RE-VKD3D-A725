#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

#ifdef PROBE_WINDOWS_AUTO
#include <wchar.h>
#include <windows.h>
#include "embedded_spirv.h"
#endif

static FILE *probe_output;

#define CHECK(call) do {     VkResult result = (call);     if (result != VK_SUCCESS) {         fprintf(probe_output, "%s failed (%d)\n", #call, result);         exit(EXIT_FAILURE);     } } while (0)

enum { GROUPS = 64, LANES = 64, CANDIDATES = GROUPS * LANES };
enum probe_mode { PROBE_SUM, PROBE_CAS, PROBE_UMAX, PROBE_VISIBILITY };

#ifndef PROBE_WINDOWS_AUTO
static uint32_t *load_shader(const char *filename, size_t *size)
{
    FILE *file = fopen(filename, "rb");
    if (!file || fseek(file, 0, SEEK_END))
        exit(EXIT_FAILURE);
    long length = ftell(file);
    if (length <= 0 || length % 4 || fseek(file, 0, SEEK_SET))
        exit(EXIT_FAILURE);
    *size = (size_t)length;
    uint32_t *code = malloc(*size);
    if (!code || fread(code, 1, *size, file) != *size)
        exit(EXIT_FAILURE);
    fclose(file);
    return code;
}

#endif

static int run_probe(const uint32_t *code, size_t code_size, enum probe_mode mode, int require_turnip,
    const uint32_t *resolve_code, size_t resolve_size)
{
    VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .apiVersion = VK_API_VERSION_1_3 };
    VkInstanceCreateInfo instance_info = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &app };
    VkInstance instance;
    CHECK(vkCreateInstance(&instance_info, NULL, &instance));

    uint32_t count = 0;
    CHECK(vkEnumeratePhysicalDevices(instance, &count, NULL));
    if (!count) {
        fputs("No Vulkan device\n", probe_output);
        return EXIT_FAILURE;
    }
    VkPhysicalDevice *devices = calloc(count, sizeof(*devices));
    if (!devices)
        return EXIT_FAILURE;
    CHECK(vkEnumeratePhysicalDevices(instance, &count, devices));
    VkPhysicalDevice physical = devices[0];
    free(devices);
    VkPhysicalDeviceDriverProperties driver = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES };
    VkPhysicalDeviceIDProperties ids = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES, .pNext = &driver };
    VkPhysicalDeviceProperties2 props = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &ids };
    vkGetPhysicalDeviceProperties2(physical, &props);
    const VkPhysicalDeviceProperties *properties = &props.properties;
    fprintf(probe_output, "Device: %s vendor=0x%04x device=0x%04x Vulkan=%u.%u.%u driverVersion=0x%08x\n",
        properties->deviceName, properties->vendorID, properties->deviceID,
        VK_API_VERSION_MAJOR(properties->apiVersion), VK_API_VERSION_MINOR(properties->apiVersion),
        VK_API_VERSION_PATCH(properties->apiVersion), properties->driverVersion);
    fprintf(probe_output, "Driver: id=%d name=%s info=%s conformance=%u.%u.%u.%u\n",
        driver.driverID, driver.driverName, driver.driverInfo, driver.conformanceVersion.major,
        driver.conformanceVersion.minor, driver.conformanceVersion.subminor,
        driver.conformanceVersion.patch);
    const uint8_t *uuids[] = { ids.deviceUUID, ids.driverUUID, properties->pipelineCacheUUID };
    const char *uuid_names[] = { "deviceUUID", "driverUUID", "pipelineCacheUUID" };
    for (size_t i = 0; i < 3; ++i) {
        fprintf(probe_output, "%s=", uuid_names[i]);
        for (size_t j = 0; j < VK_UUID_SIZE; ++j)
            fprintf(probe_output, "%02x", uuids[i][j]);
        fputc('\n', probe_output);
    }
    VkPhysicalDeviceShaderAtomicInt64Features atomics = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_ATOMIC_INT64_FEATURES };
    VkPhysicalDeviceFeatures2 features = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &atomics };
    vkGetPhysicalDeviceFeatures2(physical, &features);
    fprintf(probe_output, "Reported Vulkan features: shaderInt64=%u shaderBufferInt64Atomics=%u shaderSharedInt64Atomics=%u\n",
        features.features.shaderInt64, atomics.shaderBufferInt64Atomics, atomics.shaderSharedInt64Atomics);
    if (require_turnip && driver.driverID != VK_DRIVER_ID_MESA_TURNIP) {
        fputs("The loader did not report Mesa Turnip. No probe was dispatched.\n", probe_output);
        vkDestroyInstance(instance, NULL);
        return EXIT_FAILURE;
    }

    vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, NULL);
    VkQueueFamilyProperties *families = calloc(count, sizeof(*families));
    if (!families)
        return EXIT_FAILURE;
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, families);
    uint32_t family = 0;
    while (family < count && !(families[family].queueFlags & VK_QUEUE_COMPUTE_BIT))
        ++family;
    free(families);
    if (family == count)
        return EXIT_FAILURE;

    float priority = 1;
    VkPhysicalDeviceVulkanMemoryModelFeatures memory_model = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_MEMORY_MODEL_FEATURES };
    VkPhysicalDeviceFeatures2 supported = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &memory_model };
    vkGetPhysicalDeviceFeatures2(physical, &supported);
    if (!memory_model.vulkanMemoryModel) {
        fputs("Vulkan memory model unavailable\n", probe_output);
        return EXIT_FAILURE;
    }
    memory_model.vulkanMemoryModelDeviceScope = VK_FALSE;
    memory_model.vulkanMemoryModelAvailabilityVisibilityChains = VK_FALSE;
    VkDeviceQueueCreateInfo queue_info = { .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = family, .queueCount = 1, .pQueuePriorities = &priority };
    VkDeviceCreateInfo device_info = { .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pEnabledFeatures = &(VkPhysicalDeviceFeatures){.shaderInt64=VK_TRUE}, .pNext = &memory_model, .queueCreateInfoCount = 1, .pQueueCreateInfos = &queue_info };
    VkPhysicalDeviceBufferDeviceAddressFeatures bda = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES, .bufferDeviceAddress=1};
    VkPhysicalDeviceDescriptorBufferFeaturesEXT db = {
        .sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_BUFFER_FEATURES_EXT, .descriptorBuffer=1, .pNext=&bda};
    const int real = 1;
    VkPhysicalDeviceDescriptorIndexingFeatures indexing = {
        .sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_INDEXING_FEATURES,
        .shaderStorageBufferArrayNonUniformIndexing=1,.runtimeDescriptorArray=1};
    if(real){
        bda.pNext=&indexing;

    }
    VkPhysicalDeviceFeatures enabled={.shaderInt64=1,.shaderStorageBufferArrayDynamicIndexing=real};
    device_info.pEnabledFeatures=&enabled;
    VkPhysicalDeviceMutableDescriptorTypeFeaturesEXT mut={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MUTABLE_DESCRIPTOR_TYPE_FEATURES_EXT,
        .mutableDescriptorType=1};
    indexing.pNext=&mut;
    indexing.shaderSampledImageArrayNonUniformIndexing=1;
    enabled.shaderSampledImageArrayDynamicIndexing=1;
    memory_model.pNext=&db;
    const char *ext[] = {VK_EXT_DESCRIPTOR_BUFFER_EXTENSION_NAME, VK_EXT_MUTABLE_DESCRIPTOR_TYPE_EXTENSION_NAME};
    device_info.enabledExtensionCount=2;
    device_info.ppEnabledExtensionNames=ext;
    VkDevice device;
    CHECK(vkCreateDevice(physical, &device_info, NULL, &device));
    VkQueue queue;
    vkGetDeviceQueue(device, family, 0, &queue);

    const VkDeviceSize buffer_size = mode == PROBE_VISIBILITY ? 8 + 64 * 12 + CANDIDATES * 12
        : mode == PROBE_UMAX ? 8 + 8 * (CANDIDATES + 1)
        : mode == PROBE_CAS ? 8 + 16 * CANDIDATES : 8;
    VkBufferCreateInfo buffer_info = { .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = buffer_size, .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_RESOURCE_DESCRIPTOR_BUFFER_BIT_EXT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT };
    VkBuffer buffer;
    CHECK(vkCreateBuffer(device, &buffer_info, NULL, &buffer));
    VkMemoryRequirements req;
    VkPhysicalDeviceMemoryProperties memory_props;
    vkGetBufferMemoryRequirements(device, buffer, &req);
    vkGetPhysicalDeviceMemoryProperties(physical, &memory_props);
    const VkMemoryPropertyFlags host_flags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
        VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    uint32_t type = 0;
    while (type < memory_props.memoryTypeCount &&
           (!(req.memoryTypeBits & (1u << type)) ||
            (memory_props.memoryTypes[type].propertyFlags & host_flags) != host_flags))
        ++type;
    if (type == memory_props.memoryTypeCount) {
        fputs("No coherent host-visible memory type for the storage buffer\n", probe_output);
        return EXIT_FAILURE;
    }

    VkMemoryAllocateInfo allocation = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = req.size, .memoryTypeIndex = type };
    VkMemoryAllocateFlagsInfo flags = {.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO,
        .flags=VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT};
    allocation.pNext=&flags;
    VkDeviceMemory memory;
    CHECK(vkAllocateMemory(device, &allocation, NULL, &memory));
    CHECK(vkBindBufferMemory(device, buffer, memory, 0));
    void *mapped;
    CHECK(vkMapMemory(device, memory, 0, VK_WHOLE_SIZE, 0, &mapped));
    uint32_t *words = mapped;

    VkDescriptorSetLayoutBinding binding = { .binding = 0,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT };
    VkDescriptorSetLayoutCreateInfo layout_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .flags=VK_DESCRIPTOR_SET_LAYOUT_CREATE_DESCRIPTOR_BUFFER_BIT_EXT, .bindingCount = 1, .pBindings = &binding };
    VkDescriptorSetLayout layout;
    CHECK(vkCreateDescriptorSetLayout(device, &layout_info, NULL, &layout));

#define DB(fn) PFN_##fn fn=(PFN_##fn)vkGetDeviceProcAddr(device,#fn); if(!fn)return 2
    DB(vkGetDescriptorSetLayoutBindingOffsetEXT);
    DB(vkGetDescriptorEXT);
    DB(vkCmdBindDescriptorBuffersEXT);
    DB(vkCmdSetDescriptorBufferOffsetsEXT);
    VkPhysicalDeviceDescriptorBufferPropertiesEXT dbp={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_BUFFER_PROPERTIES_EXT};
    props.pNext=&dbp;
    vkGetPhysicalDeviceProperties2(physical,&props);
    VkBufferDeviceAddressInfo addr_info={.sType=VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO,.buffer=buffer};
    VkDeviceAddress base=vkGetBufferDeviceAddress(device,&addr_info);
    VkDescriptorAddressInfoEXT address={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_ADDRESS_INFO_EXT,.address=base,.range=512};
    VkDescriptorGetInfoEXT get={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_GET_INFO_EXT,.type=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.data.pStorageBuffer=&address};
    VkDeviceSize off;
    vkGetDescriptorSetLayoutBindingOffsetEXT(device,layout,0,&off);
    if(off+4096+dbp.storageBufferDescriptorSize>buffer_size || (base+4096)%dbp.descriptorBufferOffsetAlignment)return 2;
    vkGetDescriptorEXT(device,&get,dbp.storageBufferDescriptorSize,(char*)mapped+4096+off);
    VkDescriptorBufferBindingInfoEXT bound={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_BUFFER_BINDING_INFO_EXT,
        .address=base+4096,.usage=VK_BUFFER_USAGE_RESOURCE_DESCRIPTOR_BUFFER_BIT_EXT};
    words[256]=GROUPS; words[257]=words[258]=1;
    VkPipelineLayoutCreateInfo pipeline_layout_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1, .pSetLayouts = &layout };
    VkDescriptorSetLayout sets[4]={layout};
    VkPushConstantRange push={VK_SHADER_STAGE_COMPUTE_BIT,0,48};
    VkDescriptorType types[]={VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER};
    VkMutableDescriptorTypeListEXT list={2,types};
    VkMutableDescriptorTypeCreateInfoEXT info={.sType=VK_STRUCTURE_TYPE_MUTABLE_DESCRIPTOR_TYPE_CREATE_INFO_EXT,
        .mutableDescriptorTypeListCount=1,.pMutableDescriptorTypeLists=&list};
    binding.binding=1;
    binding.descriptorCount=4;
    binding.descriptorType=VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    CHECK(vkCreateDescriptorSetLayout(device,&layout_info,NULL,&sets[1]));
    binding.descriptorType=VK_DESCRIPTOR_TYPE_MUTABLE_EXT;
    binding.binding=0;
    binding.descriptorCount=8;
    layout_info.pNext=&info;
    CHECK(vkCreateDescriptorSetLayout(device,&layout_info,NULL,&sets[2]));
    binding.binding=4;
    binding.descriptorCount=1;
    binding.descriptorType=VK_DESCRIPTOR_TYPE_SAMPLER;
    layout_info.pNext=NULL;
    CHECK(vkCreateDescriptorSetLayout(device,&layout_info,NULL,&sets[3]));
    pipeline_layout_info.setLayoutCount=4;
    pipeline_layout_info.pSetLayouts=sets;
    pipeline_layout_info.pushConstantRangeCount=1;
    pipeline_layout_info.pPushConstantRanges=&push;
    VkPipelineLayout pipeline_layout;
    CHECK(vkCreatePipelineLayout(device, &pipeline_layout_info, NULL, &pipeline_layout));
    VkShaderModuleCreateInfo shader_info = { .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = code_size, .pCode = code };
    VkShaderModule shader;
    CHECK(vkCreateShaderModule(device, &shader_info, NULL, &shader));
    VkComputePipelineCreateInfo pipeline_info = {
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = shader, .pName = "main" },
        .layout = pipeline_layout };
    pipeline_info.flags=VK_PIPELINE_CREATE_DESCRIPTOR_BUFFER_BIT_EXT;
    VkPipeline pipeline;
    CHECK(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &pipeline_info, NULL, &pipeline));
    VkPipeline resolve_pipeline = VK_NULL_HANDLE;
    if (mode == PROBE_VISIBILITY) {
        shader_info.codeSize = resolve_size;
        shader_info.pCode = resolve_code;
        VkShaderModule resolve_shader;
        CHECK(vkCreateShaderModule(device, &shader_info, NULL, &resolve_shader));
        pipeline_info.stage.module = resolve_shader;
        CHECK(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &pipeline_info, NULL, &resolve_pipeline));
        vkDestroyShaderModule(device, resolve_shader, NULL);
    }


    int status=0;
    puts("PASS compute pair creation, mutable descriptor buffer");
    vkDestroyPipeline(device, resolve_pipeline, NULL);
    vkDestroyPipeline(device, pipeline, NULL);
    vkDestroyShaderModule(device, shader, NULL);
    vkDestroyPipelineLayout(device, pipeline_layout, NULL);

    for(int k=0;k<4;k++)vkDestroyDescriptorSetLayout(device,sets[k],NULL);
    vkUnmapMemory(device, memory);
    vkDestroyBuffer(device, buffer, NULL);
    vkFreeMemory(device, memory, NULL);
    vkDestroyDevice(device, NULL);
    vkDestroyInstance(instance, NULL);
    return status;
}


int main(int argc,char**argv){
    size_t a,b;
    probe_output=stdout;
    if(argc!=3)return 1;
    uint32_t *h=load_shader(argv[1],&a),*l=load_shader(argv[2],&b);
    int rc=run_probe(h,a,PROBE_VISIBILITY,0,l,b);
    free(h);free(l);
    return rc;
}
