#include <inttypes.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

#define CHECK(expression) do { VkResult r_ = (expression); if (r_) { \
    fprintf(stderr, "%s: VkResult %d\n", #expression, r_); exit(1); } } while(0)
#define S(name) .sType=VK_STRUCTURE_TYPE_##name

static unsigned validation_errors;
static VKAPI_ATTR VkBool32 VKAPI_CALL validation_error(VkDebugUtilsMessageSeverityFlagBitsEXT sev,
    VkDebugUtilsMessageTypeFlagsEXT type, const VkDebugUtilsMessengerCallbackDataEXT *data, void *user)
{
    (void)sev; (void)type; (void)user;
    validation_errors++;
    fprintf(stderr,"Vulkan validation error: %s\n",data->pMessage);
    return VK_FALSE;
}
static VkPipeline pipeline(VkDevice device, VkPipelineLayout layout, const char *file)
{
    FILE *f = fopen(file, "rb");
    uint32_t spirv[65536];
    if (!f) { perror(file); exit(1); }
    size_t size=fread(spirv,1,sizeof(spirv),f);
    if (!feof(f) || !size || size%4) exit(1);
    fclose(f);
    VkShaderModule module;
    CHECK(vkCreateShaderModule(device, &(VkShaderModuleCreateInfo){S(SHADER_MODULE_CREATE_INFO),
          .pCode=spirv,.codeSize=size}, NULL,&module));
    VkComputePipelineCreateInfo ci = {S(COMPUTE_PIPELINE_CREATE_INFO),.layout=layout,
          .stage={S(PIPELINE_SHADER_STAGE_CREATE_INFO),.stage=VK_SHADER_STAGE_COMPUTE_BIT,
          .module=module,.pName="main"}};
    VkPipeline p;
    CHECK(vkCreateComputePipelines(device,VK_NULL_HANDLE,1,&ci,NULL,&p));
    vkDestroyShaderModule(device,module,NULL);
    return p;
}
struct vkd3d_vk_device_procs { int unused; };
struct d3d12_device { struct vkd3d_vk_device_procs vk_procs; };
struct d3d12_command_list {
    struct d3d12_device *device;
    struct { VkCommandBuffer vk_command_buffer; } cmd;
};
#define ERR(...) ((void)0)
#define VK_CALL(expr) ((void)vk_procs, expr)
static bool gs01_first(unsigned int *v) { return !(*v)++; }
#include "worker.h"

static void barrier(VkCommandBuffer cb, VkPipelineStageFlags2 src, VkAccessFlags2 sa,
                    VkPipelineStageFlags2 dst, VkAccessFlags2 da)
{
    VkMemoryBarrier2 memory={S(MEMORY_BARRIER_2),.srcStageMask=src,.srcAccessMask=sa,
       .dstStageMask=dst,.dstAccessMask=da};
    vkCmdPipelineBarrier2(cb,&(VkDependencyInfo){S(DEPENDENCY_INFO),.memoryBarrierCount=1,.pMemoryBarriers=&memory});
}
int main(int argc, char **argv)
{
    if(argc!=6) { fputs("Usage: queue_replay BATCH SEED WORKERS ARGS FINISH\n",stderr); return 1; }
    unsigned width=strtoul(argv[1],NULL,10);
    if (!width || width >256 || 256%width) return 1;
    const char *layer="VK_LAYER_KHRONOS_validation";
    const char *extensions[]={VK_EXT_DEBUG_UTILS_EXTENSION_NAME,VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME};
    VkValidationFeatureEnableEXT enable=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT;
    VkValidationFeaturesEXT validation={S(VALIDATION_FEATURES_EXT),
        .enabledValidationFeatureCount=1,.pEnabledValidationFeatures=&enable};
    VkDebugUtilsMessengerCreateInfoEXT debug={S(DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT),.pNext=&validation,
        .messageSeverity=VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
        .messageType=VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT|VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT,
        .pfnUserCallback=validation_error};
    VkInstance instance;
    CHECK(vkCreateInstance(&(VkInstanceCreateInfo){S(INSTANCE_CREATE_INFO),.pNext=&debug,
        .enabledLayerCount=1,.ppEnabledLayerNames=&layer,
        .enabledExtensionCount=2,.ppEnabledExtensionNames=extensions,
        .pApplicationInfo=&(VkApplicationInfo){S(APPLICATION_INFO),.apiVersion=VK_API_VERSION_1_3}},NULL,&instance));
    PFN_vkCreateDebugUtilsMessengerEXT create_debug=
        (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(instance,"vkCreateDebugUtilsMessengerEXT");
    PFN_vkDestroyDebugUtilsMessengerEXT destroy_debug=
        (PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(instance,"vkDestroyDebugUtilsMessengerEXT");
    if (!create_debug || !destroy_debug) return 1;
    debug.pNext=NULL;
    VkDebugUtilsMessengerEXT debug_handle;
    CHECK(create_debug(instance,&debug,NULL,&debug_handle));
    uint32_t n=0, family=0;
    CHECK(vkEnumeratePhysicalDevices(instance,&n,NULL));
    if(!n) return 77;
    VkPhysicalDevice *physical_list=calloc(n,sizeof(*physical_list));
    if(!physical_list) return 1;
    CHECK(vkEnumeratePhysicalDevices(instance,&n,physical_list));
    VkPhysicalDevice physical=physical_list[0];
    free(physical_list);
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(physical,&props);
    printf("Vulkan execution device: %s\n",props.deviceName);
    VkPhysicalDeviceVulkanMemoryModelFeatures model={S(PHYSICAL_DEVICE_VULKAN_MEMORY_MODEL_FEATURES)};
    VkPhysicalDeviceVulkan13Features v13={S(PHYSICAL_DEVICE_VULKAN_1_3_FEATURES),.pNext=&model};
    VkPhysicalDeviceFeatures2 feats={S(PHYSICAL_DEVICE_FEATURES_2),.pNext=&v13};
    vkGetPhysicalDeviceFeatures2(physical,&feats);
    if(props.apiVersion<VK_API_VERSION_1_3 || !v13.synchronization2 || !v13.maintenance4 ||
       !model.vulkanMemoryModel) {
        fputs("Requires Vulkan 1.3 synchronization2, maintenance4 and vulkanMemoryModel\n",stderr); return 77;
    }
    vkGetPhysicalDeviceQueueFamilyProperties(physical,&n,NULL);
    VkQueueFamilyProperties *families=calloc(n,sizeof(*families));
    if(!families) return 1;
    vkGetPhysicalDeviceQueueFamilyProperties(physical,&n,families);
    while(family<n && !(families[family].queueFlags&VK_QUEUE_COMPUTE_BIT)) family++;
    free(families);
    if(family==n) return 77;
    model.vulkanMemoryModelDeviceScope=0;
    model.vulkanMemoryModelAvailabilityVisibilityChains=0;
    v13=(VkPhysicalDeviceVulkan13Features){S(PHYSICAL_DEVICE_VULKAN_1_3_FEATURES),.synchronization2=1,.maintenance4=1,.pNext=&model};
    VkDeviceQueueCreateInfo qci={S(DEVICE_QUEUE_CREATE_INFO),.queueFamilyIndex=family,
        .queueCount=1,.pQueuePriorities=&(float){1.0f}};
    VkDevice device;
    CHECK(vkCreateDevice(physical,&(VkDeviceCreateInfo){S(DEVICE_CREATE_INFO),.pNext=&v13,
        .queueCreateInfoCount=1,.pQueueCreateInfos=&qci,
        .pEnabledFeatures=&(VkPhysicalDeviceFeatures){.shaderInt64=1}},NULL,&device));
    VkQueue q;
    vkGetDeviceQueue(device,family,0,&q);
    struct payload {
        uint32_t slots[512], counts[4];
        uint32_t results[256], checks[256], args[4], cookie, output_count, salt;
    } *host;
    _Static_assert(offsetof(struct payload,results)==2064,"ring bytes");
    const VkDeviceSize bytes=sizeof(*host), arg_offset=offsetof(struct payload,args);
    VkBuffer buffer;
    CHECK(vkCreateBuffer(device,&(VkBufferCreateInfo){S(BUFFER_CREATE_INFO),.size=bytes,
        .usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT|VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT},NULL,&buffer));
    VkMemoryRequirements req;
    VkPhysicalDeviceMemoryProperties mp;
    vkGetBufferMemoryRequirements(device,buffer,&req);
    vkGetPhysicalDeviceMemoryProperties(physical,&mp);
    const VkMemoryPropertyFlags need=VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    uint32_t type=0;
    while(type<mp.memoryTypeCount && (!(req.memoryTypeBits&(1u<<type)) ||
          (mp.memoryTypes[type].propertyFlags&need)!=need)) type++;
    if(type==mp.memoryTypeCount) return 77;
    VkDeviceMemory mem;
    CHECK(vkAllocateMemory(device,&(VkMemoryAllocateInfo){S(MEMORY_ALLOCATE_INFO),
        .allocationSize=req.size,.memoryTypeIndex=type},NULL,&mem));
    CHECK(vkBindBufferMemory(device,buffer,mem,0));
    void *mapped;
    CHECK(vkMapMemory(device,mem,0,bytes,0,&mapped));
    host=mapped;

    const VkDescriptorType ssbo=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    VkDescriptorSetLayout ds_layout;
    CHECK(vkCreateDescriptorSetLayout(device,&(VkDescriptorSetLayoutCreateInfo){S(DESCRIPTOR_SET_LAYOUT_CREATE_INFO),
        .bindingCount=1,.pBindings=&(VkDescriptorSetLayoutBinding){.descriptorType=ssbo,
        .descriptorCount=1,.stageFlags=VK_SHADER_STAGE_COMPUTE_BIT}},NULL,&ds_layout));
    VkDescriptorPool dp;
    CHECK(vkCreateDescriptorPool(device,&(VkDescriptorPoolCreateInfo){S(DESCRIPTOR_POOL_CREATE_INFO),
        .maxSets=1,.poolSizeCount=1,.pPoolSizes=&(VkDescriptorPoolSize){ssbo,1}},NULL,&dp));
    VkDescriptorSet ds;
    CHECK(vkAllocateDescriptorSets(device,&(VkDescriptorSetAllocateInfo){S(DESCRIPTOR_SET_ALLOCATE_INFO),
        .descriptorPool=dp,.descriptorSetCount=1,.pSetLayouts=&ds_layout},&ds));
    vkUpdateDescriptorSets(device,1,&(VkWriteDescriptorSet){S(WRITE_DESCRIPTOR_SET),.dstSet=ds,
        .descriptorCount=1,.descriptorType=ssbo,.pBufferInfo=&(VkDescriptorBufferInfo){buffer,0,bytes}},0,NULL);
    VkPipelineLayout layout;
    CHECK(vkCreatePipelineLayout(device,&(VkPipelineLayoutCreateInfo){S(PIPELINE_LAYOUT_CREATE_INFO),
        .setLayoutCount=1,.pSetLayouts=&ds_layout},NULL,&layout));
    VkPipeline p[4];
    for(unsigned i=0;i<4;i++) p[i]=pipeline(device,layout,argv[i+2]);

    VkCommandPool pool;
    CHECK(vkCreateCommandPool(device,&(VkCommandPoolCreateInfo){S(COMMAND_POOL_CREATE_INFO),
        .queueFamilyIndex=family},NULL,&pool));
    VkCommandBuffer cb;
    CHECK(vkAllocateCommandBuffers(device,&(VkCommandBufferAllocateInfo){S(COMMAND_BUFFER_ALLOCATE_INFO),
        .commandPool=pool,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1},&cb));
    CHECK(vkBeginCommandBuffer(cb,&(VkCommandBufferBeginInfo){S(COMMAND_BUFFER_BEGIN_INFO)}));
    const VkPipelineStageFlags2 comp=VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    const VkAccessFlags2 read=VK_ACCESS_2_SHADER_STORAGE_READ_BIT, write=VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
    vkCmdFillBuffer(cb,buffer,0,offsetof(struct payload,results),0);
    barrier(cb,VK_PIPELINE_STAGE_2_CLEAR_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,comp,read|write);
    vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_COMPUTE,layout,0,1,&ds,0,NULL);
    vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,p[0]);
    vkCmdDispatch(cb,1,1,1);
    barrier(cb,comp,write,comp,read|write);
    vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,p[1]);
    struct d3d12_device fake_device={0};
    struct d3d12_command_list fake={.device=&fake_device,.cmd={cb}};
    if(width==256) vkCmdDispatch(cb,256,1,1);
    else cull01_dispatch_workers(&fake,width);
    barrier(cb,comp,write,comp,read|write);
    vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,p[2]);
    vkCmdDispatch(cb,1,1,1);
    barrier(cb,comp,write,comp|VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT,read|write|VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT);
    vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,p[3]);
    vkCmdDispatchIndirect(cb,buffer,arg_offset);
    barrier(cb,comp,write,VK_PIPELINE_STAGE_2_HOST_BIT,VK_ACCESS_2_HOST_READ_BIT);
    CHECK(vkEndCommandBuffer(cb));
    VkFence fence;
    CHECK(vkCreateFence(device,&(VkFenceCreateInfo){S(FENCE_CREATE_INFO)},NULL,&fence));
    VkSubmitInfo submit={S(SUBMIT_INFO),.commandBufferCount=1,.pCommandBuffers=&cb};

    const unsigned rounds=24;
    uint32_t digest=UINT32_C(2166136261);
    for(unsigned i=0;i<rounds;i++)
    {
        const uint32_t salt=(UINT32_C(0x5512bb9d)^((i+1)*UINT32_C(7451)));
        uint32_t cookie=0;
        memset(host,0x31,sizeof(*host));
        host->salt=salt;
        CHECK(vkQueueSubmit(q,1,&submit,fence));
        CHECK(vkWaitForFences(device,1,&fence,VK_TRUE,UINT64_C(30000000000)));
        for(unsigned k=0;k<256;k++) {
            uint32_t task=((k*37u)^salt)|1u;
            uint32_t sum=32u*task+496u, slot=task^0x14cfe2f0u;
            cookie+=1u + (sum & 255u);
            digest=(digest^host->results[k]^host->slots[k+256])*UINT32_C(16777619);
            if (host->slots[k]!=0 || host->slots[k+256]!=slot || host->results[k]!=sum || host->checks[k]!=(k<width?0u:1u)) {
                fprintf(stderr,"FAIL width %u round %u ticket %u slot=%u result=%u check=%u\n",
                       width,i,k,host->slots[k+256],host->results[k],host->checks[k]); return 1;
            }
        }
        if (host->counts[0]!=0 || host->counts[1]!=0 || host->counts[2]!=256 || host->counts[3]!=512 ||
            host->args[0]!=8 || host->args[1]!=1 || host->args[2]!=1 || host->args[3]!=0x0badfeedu ||
            host->cookie!=cookie || host->output_count!=256 || host->salt!=salt) {
            fprintf(stderr,"FAIL width %u round %u: queue counters, indirect args, canary or cookie\n",width,i); return 1;
        }
        CHECK(vkResetFences(device,1,&fence));
    }
    printf("PASS: width=%u round-count=%u same-output-digest=%08" PRIx32 "\n",width,rounds,digest);
    vkDestroyFence(device,fence,NULL);
    vkDestroyCommandPool(device,pool,NULL);
    for(unsigned i=0;i<4;i++) vkDestroyPipeline(device,p[i],NULL);
    vkDestroyPipelineLayout(device,layout,NULL);
    vkDestroyDescriptorPool(device,dp,NULL);
    vkDestroyDescriptorSetLayout(device,ds_layout,NULL);
    vkUnmapMemory(device,mem);
    vkDestroyBuffer(device,buffer,NULL);
    vkFreeMemory(device,mem,NULL);
    vkDestroyDevice(device,NULL);
    destroy_debug(instance,debug_handle,NULL);
    vkDestroyInstance(instance,NULL);
    return validation_errors != 0;
}
