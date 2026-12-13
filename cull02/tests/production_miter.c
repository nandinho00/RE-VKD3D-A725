/* Offline Lavapipe replay. Loads the user's own module by path, never ships it.
 * Synthetic roots: 0..4 CBVs, 5..8 SRVs, 9..12 UAVs, 13 mesh metadata.
 * CPU tests use subgroupSize=16. Original LocalSize32 is tested only on balanced inputs;
 * LocalSize16 selects one subgroup for uneven cases (mirroring the Adreno topology,
 * not its hardware behavior). Neither source nor lowered SPIR-V is included here. */
#include <assert.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

#define S(x) .sType = VK_STRUCTURE_TYPE_ ## x
#define VK(expr) do { VkResult rc = (expr); if (rc != VK_SUCCESS) { \
    fprintf(stderr, "%s: VkResult %d\n", #expr, rc); exit(2); } } while (0)
#define REQUIRE(test) do { if (!(test)) { fprintf(stderr, "failed: %s\n", #test); exit(1); } } while (0)

/* Exercise the production function against the real Vulkan commands. */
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

enum { N = 14, STRIDE = 262144, REGION = STRIDE + 4096, BASE = 65536,
    SIZE = BASE + REGION * N, QUEUE = 9, ITEMS = 10, COUNTS = 11, INDICES = 12 };
static size_t range(unsigned i) { return i < 5 ? 65536 : i == QUEUE ? 2064 : STRIDE; }
static uint32_t *words(uint8_t *map, unsigned i) { return (uint32_t *)(map + BASE + REGION*i); }
static void memdep(VkCommandBuffer cb, VkPipelineStageFlags2 src, VkAccessFlags2 write,
        VkPipelineStageFlags2 dst, VkAccessFlags2 read)
{
    VkMemoryBarrier2 m = { S(MEMORY_BARRIER_2), .srcStageMask=src, .srcAccessMask=write,
        .dstStageMask=dst, .dstAccessMask=read };
    vkCmdPipelineBarrier2(cb, &(VkDependencyInfo){ S(DEPENDENCY_INFO), .memoryBarrierCount=1, .pMemoryBarriers=&m });
}
int main(int argc, char **argv)
{
    REQUIRE(argc==2 || argc==3);
    bool original=argc==2;
    bool lowered=getenv("LOWERED")!=NULL;
    bool corrupt=getenv("STALE_PENDING")!=NULL;
    bool full=getenv("PREFILL_FULL")!=NULL, mixed=getenv("MIXED")!=NULL;
    bool prefill=getenv("PREFILL")!=NULL, stale=getenv("STALE_ACTIVE")!=NULL;
    bool rotated=getenv("ROTATED")!=NULL, uneven=getenv("UNEVEN")!=NULL;
    uint32_t head=getenv("HEAD")?(uint32_t)strtoul(getenv("HEAD"),NULL,0):0;
    static const unsigned sparse_offsets[]={0,1,127,256,511};
    static const unsigned fanouts[]={0,1,16,17,49,133,257,449};
    unsigned fresh=mixed?8:0;
    unsigned pref_count = full ? 512 : rotated ? 5 : 1;
    unsigned slot=prefill?(unsigned)atoi(getenv("PREFILL")):0;
    setbuf(stdout, NULL);
    FILE *f=fopen(argv[1],"rb");
    REQUIRE(f);
    REQUIRE(!fseek(f,0,SEEK_END));
    const long size=ftell(f);
    REQUIRE(size>=20 && size<1024*1024 && !(size%4));
    const size_t bytes=(size_t)size;
    REQUIRE(!fseek(f,0,SEEK_SET));
    uint32_t *heap_code=malloc(bytes);
    REQUIRE(heap_code && fread(heap_code,1,bytes,f)==bytes && fgetc(f)==EOF);
    fclose(f);
    VkInstance instance;
    const char *layer="VK_LAYER_KHRONOS_validation";
    VkValidationFeatureEnableEXT sync=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT;
    VkValidationFeaturesEXT vf={ S(VALIDATION_FEATURES_EXT), .enabledValidationFeatureCount=1,
        .pEnabledValidationFeatures=&sync };
    const char *ve=VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME;
    VK(vkCreateInstance(&(VkInstanceCreateInfo){ S(INSTANCE_CREATE_INFO),.pNext=&vf,.enabledLayerCount=1,
        .ppEnabledLayerNames=&layer, .enabledExtensionCount=1,.ppEnabledExtensionNames=&ve,
        .pApplicationInfo=&(VkApplicationInfo){ S(APPLICATION_INFO), .apiVersion=VK_API_VERSION_1_3 }},NULL,&instance));
    uint32_t n=1;
    VkPhysicalDevice phys;
    VK(vkEnumeratePhysicalDevices(instance,&n,&phys));
    VkPhysicalDeviceDescriptorBufferPropertiesEXT props={ S(PHYSICAL_DEVICE_DESCRIPTOR_BUFFER_PROPERTIES_EXT) };
    VkPhysicalDeviceSubgroupProperties sg={ S(PHYSICAL_DEVICE_SUBGROUP_PROPERTIES),.pNext=&props };
    VkPhysicalDeviceProperties2 info={ S(PHYSICAL_DEVICE_PROPERTIES_2),.pNext=&sg };
    vkGetPhysicalDeviceProperties2(phys,&info);
    REQUIRE(info.properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU);
    REQUIRE(strstr(info.properties.deviceName,"llvmpipe") && sg.subgroupSize == 16);
    REQUIRE(props.uniformBufferDescriptorSize == props.storageBufferDescriptorSize);
    REQUIRE(4096 % props.descriptorBufferOffsetAlignment==0);
    float priority=1;
    VkPhysicalDeviceRobustness2FeaturesEXT robust={ S(PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT),.nullDescriptor=1 };
    VkPhysicalDeviceMutableDescriptorTypeFeaturesEXT mut={ S(PHYSICAL_DEVICE_MUTABLE_DESCRIPTOR_TYPE_FEATURES_EXT),
        .pNext=&robust,.mutableDescriptorType=1 };
    VkPhysicalDeviceDescriptorBufferFeaturesEXT db={ S(PHYSICAL_DEVICE_DESCRIPTOR_BUFFER_FEATURES_EXT),
        .pNext=&mut, .descriptorBuffer=1 };
    VkPhysicalDeviceVulkan13Features v13={ S(PHYSICAL_DEVICE_VULKAN_1_3_FEATURES),.pNext=&db,
        .synchronization2=1,.maintenance4=1 };
    VkPhysicalDeviceVulkan12Features v12={ S(PHYSICAL_DEVICE_VULKAN_1_2_FEATURES),.pNext=&v13,
        .vulkanMemoryModel=1,.bufferDeviceAddress=1,.descriptorIndexing=1,.runtimeDescriptorArray=1,
        .shaderStorageBufferArrayNonUniformIndexing=1 };
    const char *ext[]={VK_EXT_DESCRIPTOR_BUFFER_EXTENSION_NAME, VK_EXT_MUTABLE_DESCRIPTOR_TYPE_EXTENSION_NAME,
        VK_EXT_ROBUSTNESS_2_EXTENSION_NAME};
    VkDevice d;
    VK(vkCreateDevice(phys,&(VkDeviceCreateInfo){S(DEVICE_CREATE_INFO), .pNext=&v12,
        .pEnabledFeatures=&(VkPhysicalDeviceFeatures){ .shaderStorageBufferArrayDynamicIndexing=1,
            .shaderUniformBufferArrayDynamicIndexing=1,.shaderSampledImageArrayDynamicIndexing=1 },
        .enabledExtensionCount=3,.ppEnabledExtensionNames=ext,.queueCreateInfoCount=1,
        .pQueueCreateInfos=&(VkDeviceQueueCreateInfo){S(DEVICE_QUEUE_CREATE_INFO),.queueCount=1,
            .pQueuePriorities=&priority}}, NULL, &d));
    VkQueue queue;
    vkGetDeviceQueue(d,0,0,&queue);
#define GET(name) PFN_##name name=(PFN_##name)vkGetDeviceProcAddr(d,#name); REQUIRE(name)
    GET(vkGetDescriptorSetLayoutBindingOffsetEXT);
    GET(vkGetDescriptorSetLayoutSizeEXT);
    GET(vkGetDescriptorEXT);
    GET(vkCmdBindDescriptorBuffersEXT);
    GET(vkCmdSetDescriptorBufferOffsetsEXT);
    VkBuffer buf;
    VkBufferUsageFlags usage=VK_BUFFER_USAGE_RESOURCE_DESCRIPTOR_BUFFER_BIT_EXT|VK_BUFFER_USAGE_SAMPLER_DESCRIPTOR_BUFFER_BIT_EXT;
    VK(vkCreateBuffer(d,&(VkBufferCreateInfo){ S(BUFFER_CREATE_INFO),.size=SIZE,
        .usage=usage|VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT|VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|
            VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT }, NULL, &buf));
    VkMemoryRequirements req;
    VkPhysicalDeviceMemoryProperties mp;
    vkGetBufferMemoryRequirements(d,buf,&req);
    vkGetPhysicalDeviceMemoryProperties(phys,&mp);
    uint32_t type=0;
    VkMemoryPropertyFlags mask=VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    while(type<mp.memoryTypeCount && (!(req.memoryTypeBits&(1u<<type)) ||
          (mp.memoryTypes[type].propertyFlags&mask)!=mask)) type++;
    REQUIRE(type<mp.memoryTypeCount);
    VkDeviceMemory memory;
    VK(vkAllocateMemory(d,&(VkMemoryAllocateInfo){S(MEMORY_ALLOCATE_INFO),.memoryTypeIndex=type,
        .allocationSize=req.size,.pNext=&(VkMemoryAllocateFlagsInfo){S(MEMORY_ALLOCATE_FLAGS_INFO),
        .flags=VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT}},NULL,&memory));
    VK(vkBindBufferMemory(d,buf,memory,0));
    uint8_t *map;
    VK(vkMapMemory(d,memory,0,SIZE,0,(void **)&map));
    memset(map,0,SIZE);
    VkDeviceAddress va=vkGetBufferDeviceAddress(d,&(VkBufferDeviceAddressInfo){ S(BUFFER_DEVICE_ADDRESS_INFO),.buffer=buf });
    REQUIRE(va && va%props.descriptorBufferOffsetAlignment==0);
    VkSampler sampler;
    VK(vkCreateSampler(d,&(VkSamplerCreateInfo){S(SAMPLER_CREATE_INFO)},NULL,&sampler));
    VkDescriptorSetLayout sets[4];
    VkDescriptorType choices[]={VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER};
    VkMutableDescriptorTypeCreateInfoEXT ci={S(MUTABLE_DESCRIPTOR_TYPE_CREATE_INFO_EXT),
        .mutableDescriptorTypeListCount=1,.pMutableDescriptorTypeLists=&(VkMutableDescriptorTypeListEXT){2,choices}};
    const VkDescriptorType types[]={0,VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,VK_DESCRIPTOR_TYPE_MUTABLE_EXT,VK_DESCRIPTOR_TYPE_SAMPLER};
    const unsigned counts[]={0,8,N,1};
    VkDeviceSize offsets[]={0,0,16384,32768};
    for(unsigned i=0;i<4;i++){
        VkDescriptorSetLayoutBinding binding={.binding=i==2?0:1,.descriptorCount=counts[i],
            .descriptorType=types[i],.stageFlags=VK_SHADER_STAGE_COMPUTE_BIT};
        VK(vkCreateDescriptorSetLayout(d,&(VkDescriptorSetLayoutCreateInfo){S(DESCRIPTOR_SET_LAYOUT_CREATE_INFO),
            .flags=VK_DESCRIPTOR_SET_LAYOUT_CREATE_DESCRIPTOR_BUFFER_BIT_EXT,.bindingCount=i?1:0,
            .pBindings=i?&binding:NULL,.pNext=i==2?&ci:NULL},NULL,&sets[i]));
        if(!i)continue;
        VkDeviceSize off, sz;
        vkGetDescriptorSetLayoutSizeEXT(d,sets[i],&sz);
        vkGetDescriptorSetLayoutBindingOffsetEXT(d,sets[i],binding.binding,&off);
        REQUIRE(sz<=16384);
        uint8_t *dest=map+offsets[i]+off;
        for(unsigned j=0;j<counts[i];j++){
            VkDescriptorGetInfoEXT g={ S(DESCRIPTOR_GET_INFO_EXT),.type=types[i] };
            VkDescriptorAddressInfoEXT addr={S(DESCRIPTOR_ADDRESS_INFO_EXT),
                .address=va+BASE+j*REGION,.range=range(j)};
            size_t step;
            if(i==1){g.data.pSampledImage=NULL;step=props.sampledImageDescriptorSize;}
            else if(i==2){
                step=props.storageBufferDescriptorSize;
                if(j<5){g.type=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;g.data.pUniformBuffer=&addr;}
                else{g.type=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;g.data.pStorageBuffer=&addr;}
            }else{g.data.pSampler=&sampler;step=props.samplerDescriptorSize;}
            REQUIRE(off+(j+1)*step<=sz);
            vkGetDescriptorEXT(d,&g,step,dest+j*step);
        }
    }
    VkPipelineLayout layout;
    VK(vkCreatePipelineLayout(d,&(VkPipelineLayoutCreateInfo){S(PIPELINE_LAYOUT_CREATE_INFO),
        .setLayoutCount=4,.pSetLayouts=sets,.pushConstantRangeCount=1,
        .pPushConstantRanges=&(VkPushConstantRange){VK_SHADER_STAGE_COMPUTE_BIT,0,48}},NULL,&layout));
    VkShaderModule shader;
    VK(vkCreateShaderModule(d,&(VkShaderModuleCreateInfo){ S(SHADER_MODULE_CREATE_INFO), .codeSize=bytes,
        .pCode=heap_code },NULL,&shader));
    free(heap_code);
    VkPipeline pso;
    VK(vkCreateComputePipelines(d,VK_NULL_HANDLE,1,&(VkComputePipelineCreateInfo){ S(COMPUTE_PIPELINE_CREATE_INFO),
        .stage={S(PIPELINE_SHADER_STAGE_CREATE_INFO),.stage=VK_SHADER_STAGE_COMPUTE_BIT,.module=shader,.pName="main"},
        .flags=VK_PIPELINE_CREATE_DESCRIPTOR_BUFFER_BIT_EXT,.layout=layout },NULL,&pso));
    VkCommandPool pool;
    VK(vkCreateCommandPool(d,&(VkCommandPoolCreateInfo){S(COMMAND_POOL_CREATE_INFO),
        .flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT},NULL,&pool));
    VkCommandBuffer cb;
    VK(vkAllocateCommandBuffers(d,&(VkCommandBufferAllocateInfo){S(COMMAND_BUFFER_ALLOCATE_INFO),
        .commandPool=pool,.commandBufferCount=1},&cb));
    VkFence fence;
    VK(vkCreateFence(d,&(VkFenceCreateInfo){S(FENCE_CREATE_INFO)},NULL,&fence));
    struct d3d12_device device={0};
    struct d3d12_command_list list={ .device=&device,.cmd.vk_command_buffer=cb };
    /* The unchanged 32-lane module on two CPU subgroups needs balanced,
     * even cases so both reach the same workgroup barriers. */
    const unsigned params[][2] = {
        {0,0},{2,16},{16,32},{4,64},{32,160},{48,352}, /* balanced */
        {1,1},{5,97},{17,129},{55,305},{513,0},{1,900},{32,900},{512,1}
    };
    const unsigned widths[]={256,8,1,16,32,128,64,4,2};
    for(unsigned k=0;k<(original ? 6u : sizeof(params)/sizeof(params[0]));k++){
        if(prefill && k!=(full?13:6))continue;
        if(uneven && k!=12)continue;
        for(unsigned j=0;j<sizeof(widths)/sizeof(widths[0]);j++){
            unsigned seeds=uneven?56:prefill?pref_count+fresh:params[k][0];
            unsigned children=params[k][1], width=widths[j];
            unsigned per_seed[1024], total=0;
            bool special_case=k==6 && !rotated;
            REQUIRE(seeds<=1024);
            for(unsigned i=0;i<seeds;++i)
            {
                per_seed[i]=uneven?fanouts[(5*i+3)%8u]:children;
                total+=per_seed[i];
            }
            uint32_t *q=words(map,QUEUE),*cnt=words(map,COUNTS),*mesh=words(map,13);
            for(unsigned i=0;i<N;i++){
                memset(words(map,i),0,range(i));
                memset((uint8_t *)words(map,i)+range(i),0xa5,REGION-range(i));
            }
            cnt[1]=seeds;
            if(prefill) {
                REQUIRE(slot<512);
                cnt[2]=pref_count;
                if(rotated)
                {
                    for(unsigned i=0;i<pref_count;i++)
                    {
                        uint32_t rel=full?((i*73u)&511u):sparse_offsets[i];
                        q[(head+rel)&511u]=i+1;
                    }
                    q[512]=pref_count;
                    q[514]=head;
                }
                else if(full)
                {
                    for(unsigned i=0;i<512;++i)q[(i+slot)&511]=i+1;
                    q[512]=512;
                    q[514]=511;
                }
                else
                {
                    q[slot]=corrupt?0:1;
                    q[512]=1;
                    q[514]=0;
                }
                q[513]=stale;
            }
            words(map,1)[0]=8192;
            if(children){
                if(!special_case)words(map,5)[1]=words(map,5)[3]=0x80000000u;
                uint32_t *cam=words(map,0),*world=words(map,6);
                cam[0]=cam[5]=cam[10]=0x3f800000; cam[15]=0x3f000000;
                cam[92]=cam[93]=0x44800000;
                for(unsigned i=0;i<seeds;i++){
                    words(map,8)[i]=i|(uneven?(((5*i+3)%8u)<<24):0);
                    world[20*i]=world[20*i+5]=world[20*i+10]=0x3f800000;
                    world[20*i+16]=2702970337u;
                    world[20*i+18]=256;
                }
                if(uneven) {
                    /* Per-source high byte selects one of eight fixed leaf spans.
                     * Slots use separate tables and disjoint leaf byte addresses. */
                    for(unsigned a=0;a<8;a++) {
                        unsigned list=32+a*512;
                        mesh[8+a]=4*list;
                        mesh[list]=fanouts[a];
                        for(unsigned j=0;j<fanouts[a];j++) {
                            unsigned word=8192+(a*512+j)*8;
                            mesh[list+1+j]=word*4;
                            uint32_t *bounds=mesh+word;
                            bounds[2]=0x3e800000;
                            bounds[4]=bounds[5]=bounds[6]=0x20008000;
                            bounds[7]=127u<<16;
                        }
                    }
                } else {
                    mesh[8]=128; mesh[32]=children;
                    for(unsigned x=0;x<children;x++){
                        mesh[33+x]=4096+x*32;
                        uint32_t *bounds=mesh+1024+x*8;
                        bounds[2]=0x3e800000;
                        bounds[4]=bounds[5]=bounds[6]=0x20008000;
                        bounds[7]=127u<<16;
                    }
                }
            }
            printf("seeds=%u expected-meshlets=%u batch=%u ",seeds,total,width);
            VK(vkResetCommandBuffer(cb,0));
            VK(vkBeginCommandBuffer(cb,&(VkCommandBufferBeginInfo){S(COMMAND_BUFFER_BEGIN_INFO)}));
            if(!prefill)vkCmdFillBuffer(cb,buf,BASE+QUEUE*REGION,2064,0);
            memdep(cb,VK_PIPELINE_STAGE_2_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,
                    VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_STORAGE_READ_BIT|VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
            vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,pso);
            vkCmdBindDescriptorBuffersEXT(cb,1,&(VkDescriptorBufferBindingInfoEXT){S(DESCRIPTOR_BUFFER_BINDING_INFO_EXT),
                .address=va,.usage=usage});
            vkCmdSetDescriptorBufferOffsetsEXT(cb,VK_PIPELINE_BIND_POINT_COMPUTE,layout,1,3,(uint32_t[]){0,0,0},offsets+1);
            vkCmdPushConstants(cb,layout,VK_SHADER_STAGE_COMPUTE_BIT,0,48,(uint32_t[12]){0,5,9,0,13});
            if(width==256)vkCmdDispatch(cb,256,1,1);
            else cull01_dispatch_workers(&list,width);
            memdep(cb,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
                    VK_PIPELINE_STAGE_2_HOST_BIT,VK_ACCESS_2_HOST_READ_BIT);
            VK(vkEndCommandBuffer(cb));
            VK(vkResetFences(d,1,&fence));
            VK(vkQueueSubmit(queue,1,&(VkSubmitInfo){S(SUBMIT_INFO),.commandBufferCount=1,.pCommandBuffers=&cb},fence));
            VK(vkWaitForFences(d,1,&fence,VK_TRUE,5000000000ull));
            printf("cursor=%u pending=%u active=%u read=%u write=%u counters=%u,%u,%u,%u,%u\n",
                cnt[2],q[512],q[513],q[514],q[515],cnt[5],cnt[12],cnt[20],cnt[28],cnt[29]);
            /* Compare the set of visible (object,meshlet) pairs and the one-to-one
             * raster remap. Atomic allocation order is not an invariant. */
            unsigned count=corrupt?0:total;
            unsigned special=special_case?count:0;
            unsigned normal=count-special;
            REQUIRE(cnt[5]==0 && cnt[20]==0 && cnt[12]==normal && cnt[28]==normal && cnt[29]==special);
            REQUIRE(count<=32768);
            uint8_t seen[32768]={0}, refs[32768]={0};
            for(unsigned m=0;m<count;m++){
                unsigned idx=special?8192+m:m;
                uint32_t obj=words(map,ITEMS)[2*idx], addr=words(map,ITEMS)[2*idx+1];
                REQUIRE(obj<seeds);
                unsigned addr_base=uneven?8192+((5*obj+3)%8u)*512*8:1024;
                REQUIRE(addr>=addr_base && (addr-addr_base)%8==0 && (addr-addr_base)/8<per_seed[obj]);
                unsigned object_base=0;
                for(unsigned i=0;i<obj;++i)object_base+=per_seed[i];
                REQUIRE(!seen[object_base+(addr-addr_base)/8]++);
                if(!special){
                    uint32_t ref=words(map,INDICES)[m];
                    REQUIRE(ref<normal && !refs[ref]++);
                }
            }
            REQUIRE(!normal || !words(map,INDICES)[normal]);
            if(lowered) {
                REQUIRE(q[515]==0); /* No new publications. */
                if(!prefill) REQUIRE(q[514]==0); /* No poll when queue was empty. */
                if(corrupt) REQUIRE(q[514]==512); /* Two attempts per logical WG. */
                if(full && !rotated) REQUIRE(q[514]==1023);
                if(rotated) REQUIRE(q[514]==head+512u); /* Ticket arithmetic wraps modulo 2^32. */
            } else if(k==5 || k==9) {
                REQUIRE(q[515]>512 && q[514]>512);
            }
            REQUIRE(cnt[2]==seeds+(original ? 512 : 256) && cnt[1]==seeds && q[512]==(unsigned)corrupt && q[513]==(unsigned)stale);
            for(unsigned i=0;i<512;i++)REQUIRE(!q[i]);
            for(unsigned i=0;i<N;i++)for(unsigned x=range(i);x<REGION;x++)REQUIRE(((uint8_t*)words(map,i))[x]==0xa5);
        }
    }
    vkDestroyFence(d,fence,NULL);
    vkDestroyCommandPool(d,pool,NULL);
    vkDestroyPipeline(d,pso,NULL);
    vkDestroyShaderModule(d,shader,NULL);
    vkDestroyPipelineLayout(d,layout,NULL);
    for(unsigned i=0;i<4;i++)vkDestroyDescriptorSetLayout(d,sets[i],NULL);
    vkDestroySampler(d,sampler,NULL);
    vkUnmapMemory(d,memory);
    vkDestroyBuffer(d,buf,NULL);
    vkFreeMemory(d,memory,NULL);
    vkDestroyDevice(d,NULL);
    vkDestroyInstance(instance,NULL);
    puts(original ? "PASS: unmodified LocalSize32 topology, balanced fixtures, CPU Vulkan." : "PASS: single-subgroup LocalSize16 fixtures, CPU Vulkan.");
}
