// SPDX-License-Identifier: GPL-2.0-or-later
// Host test with a recording Vulkan stub. No ICD or game assets.
#define VULKAN_HPP_NO_CONSTRUCTORS
#define VULKAN_HPP_NO_EXCEPTIONS
#include <vulkan/vulkan.hpp>
#include <cassert>
#include "gow137_queue.h"
#include "gow170_library.h"
static std::atomic<int> live{}, vertex{}, fragment{}, linked{};
static bool reject;
extern "C" VKAPI_ATTR VkResult VKAPI_CALL vkCreateGraphicsPipelines(
    VkDevice,VkPipelineCache,uint32_t count,const VkGraphicsPipelineCreateInfo* ci,
    const VkAllocationCallbacks*,VkPipeline* out) {
    assert(count==1 && ci->pNext);
    if (ci->flags && !ci->stageCount) {
        auto parts=static_cast<const VkGraphicsPipelineLibraryCreateInfoEXT*>(ci->pNext);
        assert((parts->flags==1 && ci->pInputAssemblyState) ||
               (parts->flags==8 && ci->pColorBlendState && parts->pNext));
    } else if (ci->stageCount) {
        assert(ci->stageCount==1 && ci->flags==VK_PIPELINE_CREATE_LIBRARY_BIT_KHR);
        auto parts=static_cast<const VkGraphicsPipelineLibraryCreateInfoEXT*>(ci->pNext);
        assert(parts->sType==VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_LIBRARY_CREATE_INFO_EXT);
        if (ci->pStages->stage==VK_SHADER_STAGE_VERTEX_BIT) {
            assert(parts->flags==2 && !ci->pColorBlendState);
            ++vertex;
        } else {
            assert(parts->flags==4 && parts->pNext && !ci->pRasterizationState);
            if (reject) return VK_ERROR_OUT_OF_HOST_MEMORY;
            ++fragment;
        }
    } else {
        auto link=static_cast<const VkPipelineLibraryCreateInfoKHR*>(ci->pNext);
        assert(!ci->flags && link->libraryCount==4 && link->pLibraries[2] && link->pLibraries[3] && link->pLibraries[0] && link->pLibraries[1]);
        ++linked;
    }
    static std::atomic<uintptr_t> serial{1};
    *out=reinterpret_cast<VkPipeline>(++serial);
    ++live;
    return VK_SUCCESS;
}
extern "C" VKAPI_ATTR void VKAPI_CALL vkDestroyPipeline(VkDevice,VkPipeline p,const VkAllocationCallbacks*) {
    assert(p);
    --live;
}
int main() {
    Gow137::Queue q(4), small(2);
    assert(!small.Fork170([]{}).valid());
    const vk::Device device{reinterpret_cast<VkDevice>(uintptr_t(1))};
    auto create=[&](const vk::GraphicsPipelineCreateInfo& ci) {
        return Gow170::CreatePart(device,{},ci);
    };
    vk::PipelineRenderingCreateInfo rendering{};
    vk::PipelineShaderStageCreateInfo stages[2]{{.stage=vk::ShaderStageFlagBits::eVertex},
                                                {.stage=vk::ShaderStageFlagBits::eFragment}};
    vk::PipelineInputAssemblyStateCreateInfo input{};
    vk::PipelineMultisampleStateCreateInfo samples{};
    vk::PipelineColorBlendStateCreateInfo blend{};
    vk::GraphicsPipelineCreateInfo full{.pNext=&rendering,.stageCount=2,.pStages=stages,
        .pInputAssemblyState=&input,.pMultisampleState=&samples,.pColorBlendState=&blend};
    q.vertices170=std::make_shared<Gow170::VertexPool>();
    stages[0].module=reinterpret_cast<VkShaderModule>(uintptr_t(1));
    stages[1].module=reinterpret_cast<VkShaderModule>(uintptr_t(2));
    Gow170::Fragment cache;
    cache.vertex.state={1,2,3,4,5,6,7,8,9};
    auto build=[&](bool alt=false){
        return Gow170::Link(full,q,cache,alt,create);
    };
    rendering.viewMask=1;
    assert(!build());
    rendering.viewMask=0;
    q.Submit([&]{assert(build());}).get();
    q.Drain();
    assert(build(true));
    assert(build());
    assert(vertex==2 && fragment==1 && linked==3 && Gow170::allHits==1 && live==4);
    blend.logicOpEnable=1;
    assert(build());
    assert(live==5 && vertex==2 && fragment==1 && Gow170::allHits==1);
    cache.vertex.state.back()++;
    assert(build());
    assert(vertex==3 && fragment==2 && linked==5);
    for(unsigned i=0;i<50;++i) {
        cache.vertex.state[1]=i;
        assert(build());
    }
    assert(live<=64);
    q.vertices170->Clear();
    assert(!live);
    {
        Gow170::PartPool pool;
        const Gow170::VertexKey k{stages[0].module,{1,2,3}};
        std::atomic<unsigned> calls{};
        std::promise<void> start,release;
        auto barrier=release.get_future().share();
        auto request=[&]{
            bool joined=false;
            auto v=pool.Obtain(k,[&]{
                if (++calls==1) start.set_value();
                barrier.wait();
                return vk::UniquePipeline{};
            },joined);
            assert(v && !*v);
        };
        auto owner=q.Submit(request);
        start.get_future().wait();
        auto other=q.Submit(request);
        while (!Gow170::shared171.load()) std::this_thread::yield();
        release.set_value();
        owner.get();
        other.get();
        assert(calls==1);
        pool.Clear();
    }
    {
        std::promise<void> release;
        auto gate=release.get_future().share();
        std::atomic<int> entered{};
        for(int i=0;i<4;++i) q.Submit([&]{ ++entered; gate.wait(); });
        while(entered.load()!=4) std::this_thread::yield();
        assert(!build());
        const int before=fragment;
        std::promise<void> started,finish;
        auto future=finish.get_future();
        Gow170::VertexKey key{stages[1].module,{1,9,
            uint32_t(samples.rasterizationSamples),0,0,0,0}};
        key.state[1]=cache.vertex.state.back();
        auto owner=std::async(std::launch::async,[&]{
            bool joined=false;
            auto part=q.vertices170->parts[2].Obtain(key,[&]{
                started.set_value();
                future.wait();
                vk::GraphicsPipelineLibraryCreateInfoEXT lib{
                    .pNext=&rendering,.flags=vk::GraphicsPipelineLibraryFlagBitsEXT::eFragmentShader};
                vk::GraphicsPipelineCreateInfo ci{.pNext=&lib,.flags=vk::PipelineCreateFlagBits::eLibraryKHR,
                    .stageCount=1,.pStages=stages+1};
                return create(ci);
            },joined);
            assert(!joined && *part);
        });
        started.get_future().wait();
        const auto old=Gow170::shared171.load();
        auto follower=std::async(std::launch::async,[&]{assert(build());});
        while (Gow170::shared171.load()==old) std::this_thread::yield();
        finish.set_value();
        follower.get();
        owner.get();
        assert(fragment==before+1);
        release.set_value();
        q.Drain();
        q.vertices170->Clear();
        assert(!live);
    }
    reject=true;
    assert(!build());
    assert(Gow170::policy.disabled && !live);
    {
        Gow137::Queue serial(1);
        std::promise<void> entered,release;
        int a=0,b=0,n=0;
        auto gate=serial.Submit([&]{entered.set_value();release.get_future().wait();});
        entered.get_future().wait();
        auto first=serial.Submit([&]{a=++n;},&a);
        auto second=serial.Submit([&]{b=++n;},&b);
        assert(serial.Promote170(&b));
        release.set_value();
        first.get();second.get();gate.get();
        assert(b==1 && a==2 && !serial.Promote170(&b));
    }
    std::atomic<unsigned> complete{};
    for(unsigned i=0;i<1024;++i) q.Submit([&]{
        auto job=q.Fork170([&]{++complete;});
        if(job.valid()) job.get();
        else ++complete;
    });
    q.Drain();
    assert(complete==1024);
}
