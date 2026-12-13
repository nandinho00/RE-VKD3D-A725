// SPDX-License-Identifier: MIT
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

#define N 12
#define G 64
#define S(n) .sType = VK_STRUCTURE_TYPE_##n
#define NEED(e) do { if (!(e)) { fprintf(stderr, "failed: %s\n", #e); exit(1); } } while (0)
#define VK(e) do { VkResult r_=(e); if (r_ != VK_SUCCESS) { \
    fprintf(stderr, "%s: VkResult %d\n", #e, r_); exit(2); } } while (0)

struct result {
    uint32_t object, packed, dx0, dx1, upper0, upper1, signed0, signed1, strict_ok, raw_ok, strict_header, raw_header;
};
struct fixture {
    uint32_t geom[G], culled[N][2], remap[N];
    struct result out[N];
};
_Static_assert(sizeof(struct result) == 48, "std430 result ABI");
_Static_assert(sizeof(struct fixture) == 976, "std430 fixture ABI");

static uint32_t signature(const uint32_t *data, uint32_t first, uint32_t second)
{
    uint32_t v=2166136261u;
    for (unsigned i=0; i<4; i++) v=(v^data[first+i])*16777619u;
    for (unsigned i=0; i<4; i++) v=(v^data[second+i])*16777619u;
    return v;
}

int main(int argc, char **argv)
{
    NEED(argc==2);
    FILE *f=fopen(argv[1],"rb");
    NEED(f && fseek(f,0,SEEK_END)==0);
    long size=ftell(f);
    NEED(size>=20 && size<1L<<20 && size%4==0 && fseek(f,0,SEEK_SET)==0);
    uint32_t *code=malloc((size_t)size);
    NEED(code && fread(code,1,(size_t)size,f)==(size_t)size);
    fclose(f);

    VkInstance instance;
    const char *layer="VK_LAYER_KHRONOS_validation";
    VK(vkCreateInstance(&(VkInstanceCreateInfo){S(INSTANCE_CREATE_INFO),
        .pApplicationInfo=&(VkApplicationInfo){S(APPLICATION_INFO),.apiVersion=VK_API_VERSION_1_2},
        .enabledLayerCount=1,.ppEnabledLayerNames=&layer},NULL,&instance));
    VkPhysicalDevice phys;
    uint32_t count=1;
    VK(vkEnumeratePhysicalDevices(instance,&count,&phys));
    NEED(count==1);
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(phys,&props);
    NEED(props.deviceType==VK_PHYSICAL_DEVICE_TYPE_CPU && strstr(props.deviceName,"llvmpipe"));
    VkQueueFamilyProperties qprops[64];
    count=64;
    vkGetPhysicalDeviceQueueFamilyProperties(phys,&count,qprops);
    uint32_t family=0;
    while (family<count && !(qprops[family].queueFlags&VK_QUEUE_COMPUTE_BIT)) family++;
    NEED(family<count);
    VkDevice device;
    float priority=1.0f;
    VK(vkCreateDevice(phys,&(VkDeviceCreateInfo){S(DEVICE_CREATE_INFO),.queueCreateInfoCount=1,
        .pQueueCreateInfos=&(VkDeviceQueueCreateInfo){S(DEVICE_QUEUE_CREATE_INFO),.queueFamilyIndex=family,
            .queueCount=1,.pQueuePriorities=&priority}},NULL,&device));
    VkQueue queue;
    vkGetDeviceQueue(device,family,0,&queue);

    VkBuffer buffer;
    VK(vkCreateBuffer(device,&(VkBufferCreateInfo){S(BUFFER_CREATE_INFO),.size=sizeof(struct fixture),
        .usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT},NULL,&buffer));
    VkMemoryRequirements req;
    VkPhysicalDeviceMemoryProperties mp;
    vkGetBufferMemoryRequirements(device,buffer,&req);
    vkGetPhysicalDeviceMemoryProperties(phys,&mp);
    VkMemoryPropertyFlags flags=VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    uint32_t type=0;
    while (type<mp.memoryTypeCount && (!(req.memoryTypeBits&(1u<<type)) ||
        (mp.memoryTypes[type].propertyFlags&flags)!=flags)) type++;
    NEED(type<mp.memoryTypeCount);
    VkDeviceMemory memory;
    VK(vkAllocateMemory(device,&(VkMemoryAllocateInfo){S(MEMORY_ALLOCATE_INFO),.allocationSize=req.size,
        .memoryTypeIndex=type},NULL,&memory));
    VK(vkBindBufferMemory(device,buffer,memory,0));
    void *map;
    VK(vkMapMemory(device,memory,0,VK_WHOLE_SIZE,0,&map));
    struct fixture *data=map;
    memset(data,0xa5,sizeof(*data));

    // Mixed class1 flag and unflagged records for the same leaf. The valid
    // header at 56 is exactly adjacent to the descriptor end. Invalid-index
    // cases test bounds/math only, never dereference outside geometry.
    static const uint32_t packed_values[N] = {
        0, 0x80000000u, 20, 0x80000014u, 56, 0x80000038u,
        57, 0x80000039u, 0x40000038u, 0xC0000014u, 0x3ffffffcu, 0xbfffffffu
    };
    static const uint32_t perm[N]={5,0,9,1,10,4,8,2,11,7,3,6};
    for (uint32_t i=0;i<N;i++) {
        data->culled[i][0]=0x4400u+i*13u;
        data->culled[i][1]=packed_values[i];
        data->remap[i]=perm[i];
    }
    for (uint32_t i=0;i<G;i++) data->geom[i]=(0xace65310u ^ i*0x09113a9fu)+i*11u;

    VkDescriptorSetLayoutBinding bindings[2];
    for (unsigned i=0;i<2;i++) bindings[i]=(VkDescriptorSetLayoutBinding){.binding=i,.descriptorCount=1,
        .descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.stageFlags=VK_SHADER_STAGE_COMPUTE_BIT};
    VkDescriptorSetLayout set_layout;
    VK(vkCreateDescriptorSetLayout(device,&(VkDescriptorSetLayoutCreateInfo){S(DESCRIPTOR_SET_LAYOUT_CREATE_INFO),
        .bindingCount=2,.pBindings=bindings},NULL,&set_layout));
    VkPipelineLayout layout;
    VK(vkCreatePipelineLayout(device,&(VkPipelineLayoutCreateInfo){S(PIPELINE_LAYOUT_CREATE_INFO),
        .setLayoutCount=1,.pSetLayouts=&set_layout},NULL,&layout));
    VkDescriptorPool dp;
    VK(vkCreateDescriptorPool(device,&(VkDescriptorPoolCreateInfo){S(DESCRIPTOR_POOL_CREATE_INFO),
        .maxSets=1,.poolSizeCount=1,.pPoolSizes=&(VkDescriptorPoolSize){VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,2}},NULL,&dp));
    VkDescriptorSet set;
    VK(vkAllocateDescriptorSets(device,&(VkDescriptorSetAllocateInfo){S(DESCRIPTOR_SET_ALLOCATE_INFO),
        .descriptorPool=dp,.descriptorSetCount=1,.pSetLayouts=&set_layout},&set));
    NEED(sizeof(data->geom)%props.limits.minStorageBufferOffsetAlignment==0);
    VkDescriptorBufferInfo dbuf[2]={{.buffer=buffer,.offset=sizeof(data->geom),
        .range=sizeof(*data)-sizeof(data->geom)},{.buffer=buffer,.range=sizeof(data->geom)}};
    VkWriteDescriptorSet writes[2];
    for (unsigned i=0;i<2;i++) writes[i]=(VkWriteDescriptorSet){S(WRITE_DESCRIPTOR_SET),.dstSet=set,
        .dstBinding=i,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.pBufferInfo=&dbuf[i]};
    vkUpdateDescriptorSets(device,2,writes,0,NULL);

    VkShaderModule module;
    VK(vkCreateShaderModule(device,&(VkShaderModuleCreateInfo){S(SHADER_MODULE_CREATE_INFO),
        .codeSize=(size_t)size,.pCode=code},NULL,&module));
    free(code);
    VkPipeline pso;
    VK(vkCreateComputePipelines(device,VK_NULL_HANDLE,1,&(VkComputePipelineCreateInfo){S(COMPUTE_PIPELINE_CREATE_INFO),
        .stage={S(PIPELINE_SHADER_STAGE_CREATE_INFO),.stage=VK_SHADER_STAGE_COMPUTE_BIT,
        .module=module,.pName="main"},.layout=layout},NULL,&pso));
    VkCommandPool cp;
    VK(vkCreateCommandPool(device,&(VkCommandPoolCreateInfo){S(COMMAND_POOL_CREATE_INFO),.queueFamilyIndex=family},NULL,&cp));
    VkCommandBuffer cmd;
    VK(vkAllocateCommandBuffers(device,&(VkCommandBufferAllocateInfo){S(COMMAND_BUFFER_ALLOCATE_INFO),
        .commandPool=cp,.commandBufferCount=1},&cmd));
    VK(vkBeginCommandBuffer(cmd,&(VkCommandBufferBeginInfo){S(COMMAND_BUFFER_BEGIN_INFO)}));
    vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pso);
    vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,layout,0,1,&set,0,NULL);
    vkCmdDispatch(cmd,1,1,1);
    vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,1,
        &(VkMemoryBarrier){S(MEMORY_BARRIER),.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT,
        .dstAccessMask=VK_ACCESS_HOST_READ_BIT},0,NULL,0,NULL);
    VK(vkEndCommandBuffer(cmd));
    VkFence fence;
    VK(vkCreateFence(device,&(VkFenceCreateInfo){S(FENCE_CREATE_INFO)},NULL,&fence));
    VK(vkQueueSubmit(queue,1,&(VkSubmitInfo){S(SUBMIT_INFO),.commandBufferCount=1,.pCommandBuffers=&cmd},fence));
    VK(vkWaitForFences(device,1,&fence,VK_TRUE,10ull*1000*1000*1000));

    unsigned strict_pass=0, guarded_raw_pass=0, address_disagreements=0, valid_header_disagreements=0;
    for (unsigned i=0;i<N;i++) {
        const uint32_t p=packed_values[perm[i]];
        const uint64_t wide0=(uint64_t)p*4u, wide1=wide0+16u;
        const int64_t signed_index=p>=0x80000000u ? (int64_t)p-0x100000000ll : (int64_t)p;
        const int64_t signed0=signed_index*4, signed1=signed0+16;
        const uint32_t dx0=(uint32_t)wide0/4u, dx1=(uint32_t)wide1/4u;
        const uint32_t strict=dx0<=G-8 && dx1==dx0+4;
        const uint32_t raw=p<=G-8;
        uint32_t strict_header=strict?signature(data->geom,dx0,dx1):0;
        uint32_t raw_header=raw?signature(data->geom,p,p+4):0;
        const struct result expect={0x4400u+perm[i]*13u,p,dx0,dx1,(uint32_t)(wide0>>32),
            (uint32_t)(wide1>>32),(uint32_t)((uint64_t)signed0>>32),
            (uint32_t)((uint64_t)signed1>>32),strict,raw,strict_header,raw_header};
        NEED(memcmp(&data->out[i],&expect,sizeof(expect))==0);
        strict_pass+=strict;
        guarded_raw_pass+=raw;
        NEED(raw == (signed0>=0 && signed1+16<=G*4));
        address_disagreements+=(wide0!=(uint32_t)wide0 || wide1!=(uint32_t)wide1);
        valid_header_disagreements+=strict&&!raw;
    }
    NEED(strict_pass==8 && guarded_raw_pass==3 && address_disagreements==8 &&
         valid_header_disagreements==5);
    NEED(signature(data->geom,0,4)!=signature(data->geom,20,24));
    NEED(signature(data->geom,20,24)!=signature(data->geom,56,60));
    printf("%u records: %u strict valid headers, %u raw in-range headers, %u wide address differences, "
        "%u strict valid headers rejected by guarded raw path\n",
        N,strict_pass,guarded_raw_pass,address_disagreements,valid_header_disagreements);

    vkDestroyFence(device,fence,NULL);
    vkDestroyCommandPool(device,cp,NULL);
    vkDestroyPipeline(device,pso,NULL);
    vkDestroyShaderModule(device,module,NULL);
    vkDestroyDescriptorPool(device,dp,NULL);
    vkDestroyPipelineLayout(device,layout,NULL);
    vkDestroyDescriptorSetLayout(device,set_layout,NULL);
    vkUnmapMemory(device,memory);
    vkDestroyBuffer(device,buffer,NULL);
    vkFreeMemory(device,memory,NULL);
    vkDestroyDevice(device,NULL);
    vkDestroyInstance(instance,NULL);
    return 0;
}
