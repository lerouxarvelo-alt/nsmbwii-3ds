// Local, offscreen Vulkan frontend for the test core. No Mac UI interaction.
#include "libretro_vulkan.h"
#include <mutex>
namespace vkt {
retro_hw_render_callback cb;
retro_hw_render_context_negotiation_interface_vulkan *neg;
retro_hw_render_interface_vulkan driver{};
retro_vulkan_context v{};
VkInstance instance;
VkCommandPool pool;
VkCommandBuffer command;
VkBuffer buffer;
VkDeviceMemory memory;
uint32_t *pixels;
std::mutex queue_mutex;
retro_vulkan_image image;
std::vector<VkSemaphore> wait;
VkSemaphore done;
std::vector<VkCommandBuffer> cmds;
int index=0;
bool img=false;
#define OK(x) do{VkResult err=(x);if(err!=VK_SUCCESS){std::cerr<<"Vulkan failed "<<#x<<" -> "<<err<<std::endl;_Exit(7);}}while(0)
void setImage(void*,const retro_vulkan_image *i,unsigned n,const VkSemaphore* s,uint32_t family){
    if(!i)return;
    image=*i;img=true;
    if(n)wait.assign(s,s+n);
}
uint32_t sync(void*){return index;}
uint32_t mask(void*){return 3;}
void setCommands(void*,unsigned n,const VkCommandBuffer *commands){if(n)cmds.assign(commands,commands+n);}
void waitSync(void*){}
void lock(void*){queue_mutex.lock();}
void unlock(void*){queue_mutex.unlock();}
void signal(void*,VkSemaphore s){done=s;}
VkInstance makeInstance(void*, const VkInstanceCreateInfo *ci){
    VkInstance h=nullptr;
    OK(vkCreateInstance(ci,nullptr,&h));
    return h;
}
VkDevice makeDevice(VkPhysicalDevice gpu,void*,const VkDeviceCreateInfo *ci){
    VkDevice h=nullptr;
    OK(vkCreateDevice(gpu,ci,nullptr,&h));
    return h;
}
bool handle(unsigned cmd,void *data){
    switch(cmd){
    case RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER: *(retro_hw_context_type*)data=RETRO_HW_CONTEXT_VULKAN;return true;
    case RETRO_ENVIRONMENT_GET_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE_SUPPORT:{
        auto*p=(retro_hw_render_context_negotiation_interface*)data;
        if(p->interface_type!=RETRO_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE_VULKAN)return false;
        p->interface_version=2;return true;
    }
    case RETRO_ENVIRONMENT_SET_HW_RENDER:{
        auto *p=(retro_hw_render_callback*)data;
        if(p->context_type!=RETRO_HW_CONTEXT_VULKAN)return false;
        cb=*p;return true;
    }
    case RETRO_ENVIRONMENT_SET_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE:
        neg=(retro_hw_render_context_negotiation_interface_vulkan*)data;
        std::cerr<<"negotiation "<<neg->interface_version<<"\n";return true;
    case RETRO_ENVIRONMENT_GET_HW_RENDER_INTERFACE:
        if(!driver.instance)return false;
        *(retro_hw_render_interface_vulkan**)data=&driver;return true;
    default:return false;
    }
}
void init(){
    if(!cb.context_reset){std::cerr<<"No Vulkan reset provided\n";return;}
    VkApplicationInfo ap{VK_STRUCTURE_TYPE_APPLICATION_INFO};ap.pApplicationName="IceQA";ap.apiVersion=VK_API_VERSION_1_2;
    auto info=(neg&&neg->get_application_info)?neg->get_application_info():&ap;
    VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ci.pApplicationInfo=info;
    if(neg&&neg->interface_version>=2&&neg->create_instance){
        instance=neg->create_instance(vkGetInstanceProcAddr,info,makeInstance,nullptr);
    }else instance=makeInstance(nullptr,&ci);
    uint32_t ngpu=1;
    OK(vkEnumeratePhysicalDevices(instance,&ngpu,&v.gpu));
    VkPhysicalDeviceProperties props;vkGetPhysicalDeviceProperties(v.gpu,&props);
    std::cerr<<"GPU "<<props.deviceName<<std::endl;
    bool got=false;
    if(neg&&neg->interface_version>=2&&neg->create_device2)
        got=neg->create_device2(&v,instance,v.gpu,VK_NULL_HANDLE,vkGetInstanceProcAddr,makeDevice,nullptr);
    else if(neg&&neg->create_device){
        VkPhysicalDeviceFeatures empty{};
        got=neg->create_device(&v,instance,v.gpu,VK_NULL_HANDLE,vkGetInstanceProcAddr,nullptr,0,nullptr,0,&empty);
    }
    if(!got){
        vkEnumeratePhysicalDevices(instance,&ngpu,&v.gpu);
        VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};float f=1;
        q.queueCount=1;q.pQueuePriorities=&f;
        VkPhysicalDeviceFeatures feats{};vkGetPhysicalDeviceFeatures(v.gpu,&feats);
        VkDeviceCreateInfo d{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
        d.queueCreateInfoCount=1;d.pQueueCreateInfos=&q;d.pEnabledFeatures=&feats;
        v.device=makeDevice(v.gpu,nullptr,&d);v.queue_family_index=0;
        vkGetDeviceQueue(v.device,0,0,&v.queue);
    }
    std::cerr<<"Vulkan context created "<<got<<std::endl;
    driver={RETRO_HW_RENDER_INTERFACE_VULKAN,5,&v,instance,v.gpu,v.device,vkGetDeviceProcAddr,vkGetInstanceProcAddr,v.queue,
        v.queue_family_index,setImage,sync,mask,setCommands,waitSync,lock,unlock,signal};
    VkCommandPoolCreateInfo pi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pi.queueFamilyIndex=v.queue_family_index;pi.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    OK(vkCreateCommandPool(v.device,&pi,nullptr,&pool));
    VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};ai.commandPool=pool;ai.commandBufferCount=1;
    OK(vkAllocateCommandBuffers(v.device,&ai,&command));
    VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bi.size=2048*2048*4;bi.usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    OK(vkCreateBuffer(v.device,&bi,nullptr,&buffer));
    VkMemoryRequirements r;vkGetBufferMemoryRequirements(v.device,buffer,&r);
    VkPhysicalDeviceMemoryProperties mp;vkGetPhysicalDeviceMemoryProperties(v.gpu,&mp);
    VkMemoryAllocateInfo mi{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};mi.allocationSize=r.size;
    for(unsigned i=0;i<mp.memoryTypeCount;i++){
        const unsigned fp=VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        if((r.memoryTypeBits&(1<<i)) && (mp.memoryTypes[i].propertyFlags&fp)==fp){mi.memoryTypeIndex=i;break;}
    }
    OK(vkAllocateMemory(v.device,&mi,nullptr,&memory));OK(vkBindBufferMemory(v.device,buffer,memory,0));
    OK(vkMapMemory(v.device,memory,0,r.size,0,(void**)&pixels));
    cb.context_reset();
}
void read(unsigned width,unsigned height,bool capture){
    if(!img || !width || !height || width*height>2048*2048)return;
    std::lock_guard<std::mutex> l(queue_mutex);
    // Run every game tick. Only the explicit snapshots and movie frames
    // need a GPU-to-CPU transfer. Preserve all core submits and semaphores.
    if(capture) {
    OK(vkResetCommandBuffer(command,0));
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};bi.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    OK(vkBeginCommandBuffer(command,&bi));
    VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    b.srcAccessMask=VK_ACCESS_MEMORY_WRITE_BIT;b.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
    b.oldLayout=image.image_layout;b.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
    b.image=image.create_info.image;b.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
    vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,nullptr,0,nullptr,1,&b);
    VkBufferImageCopy cp{}; cp.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};cp.imageExtent={width,height,1};
    vkCmdCopyImageToBuffer(command,b.image,b.newLayout,buffer,1,&cp);
    std::swap(b.oldLayout,b.newLayout);b.srcAccessMask=VK_ACCESS_TRANSFER_READ_BIT;b.dstAccessMask=VK_ACCESS_MEMORY_READ_BIT;
    vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,0,0,nullptr,0,nullptr,1,&b);
    OK(vkEndCommandBuffer(command));
    cmds.push_back(command);
    }
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};si.commandBufferCount=cmds.size();si.pCommandBuffers=cmds.data();
    std::vector<VkPipelineStageFlags> stages(wait.size(),VK_PIPELINE_STAGE_ALL_COMMANDS_BIT);
    si.waitSemaphoreCount=wait.size();si.pWaitSemaphores=wait.data();si.pWaitDstStageMask=stages.data();
    if(done){si.signalSemaphoreCount=1;si.pSignalSemaphores=&done;}
    OK(vkQueueSubmit(v.queue,1,&si,VK_NULL_HANDLE));OK(vkQueueWaitIdle(v.queue));
    if(capture) {
    screen.resize(width*height);w=width;h=height;
    auto fmt=image.create_info.format;
    for(unsigned i=0;i<w*h;i++){
        auto z=pixels[i];
        if(fmt==VK_FORMAT_R8G8B8A8_UNORM || fmt==VK_FORMAT_R8G8B8A8_SRGB)z=((z&255)<<16)|((z>>16)&255)|(z&0xff00);
        screen[i]=z;
    }
    }
    index^=1;img=false;wait.clear();cmds.clear();done=VK_NULL_HANDLE;
}
void close(){
    if(!instance)return;
    vkDeviceWaitIdle(v.device);
    if(cb.context_destroy) cb.context_destroy();
    vkDeviceWaitIdle(v.device);
    vkDestroyCommandPool(v.device,pool,nullptr);
    vkUnmapMemory(v.device,memory);vkDestroyBuffer(v.device,buffer,nullptr);vkFreeMemory(v.device,memory,nullptr);
    if(neg&&neg->destroy_device)neg->destroy_device();
    vkDestroyDevice(v.device,nullptr);vkDestroyInstance(instance,nullptr);
}
}
