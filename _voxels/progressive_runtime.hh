#pragma once

#include "dispatch_runtime.hh"

#include "gui_runtime.hh"
#include "voxel_field_runtime.hh"
#include "atmosphere_runtime.hh"

namespace progressive_runtime
{

struct Args
{
    voxel_field_runtime::Args voxel_field;
    gui_runtime::Args gui;
    atmosphere_runtime::Args atmosphere;

    numtk::vec2u framebuffer_size;
    uint32_t swapchain_index;
    VkImage swapchain_image;
    uint32_t progressive_frame_index;
    float exposure;
    uint32_t tonemapping;
};

vkrg::layout::RuntimeRoutines Routines();
vkrg::layout::DispatchGraph RenderGraph(dstk::Registry& _registry);

} // namespace progressive_runtime

namespace progressive_runtime
{

struct Impl
{
    vktk::Texture primary_pass_color;
    vktk::Texture primary_pass_depth;
    vktk::Texture accumulated_color;
    VkSampler nearest_sampler;

    void Destroy(vkrg::runtime::DispatchLogic _logic);

    void OnModuleScopeOpen(vkrg::runtime::DispatchLogic _logic);
    void OnModuleScopeClose(vkrg::runtime::DispatchLogic _logic) {}
    void OnSwapchainScopeOpen(vkrg::runtime::DispatchLogic _logic,
                              vktk::Swapchain const& _swapchain);
    void OnSwapchainScopeClose(vkrg::runtime::DispatchLogic _logic) {}

    void UpdateBindings(vkrg::runtime::DispatchLogic _logic,
                        Args const& _args);
    void PostSubmit(vkrg::runtime::DispatchLogic _logic,
                    VkFence _fence);
};

vkrg::layout::RuntimeRoutines Routines() {
    return vkrg::layout::RuntimeGenerator<Impl, Args>::Make();
}

#if 0
dispatch_runtime_t Create(dstk::Registry* _registry)
{
    dispatch_runtime_t runtime = {};
    runtime.registry = _registry;
    runtime.graph = RenderGraph(*_registry);
    runtime.impl = new Impl{};

    {
        dstk::Registry::Node node = runtime.graph["FramebufferDispatch"];
        dispatch_runtime_t* component = _registry->BindComponent(
            node,
            voxel_field_runtime::Create(_registry));
        runtime.graph.BindSubgraph(node, &component->graph);
    }

    {
        dstk::Registry::Node node = runtime.graph["FramebufferScreenSpace"]["GUISubpass"];
        dispatch_runtime_t* component = _registry->BindComponent(
            node,
            gui_runtime::Create(_registry));
        runtime.graph.BindSubgraph(node, &component->graph);
    }

    {
        vkrg::layout::RuntimeRoutines* routines =
            _registry->ComponentLookup<vkrg::layout::RuntimeRoutines>(
                runtime.graph["AtmosphereDispatch"]);
        routines->impl = routines->Create();
    }

#if 0
    {
        dstk::Registry::Node node = runtime.graph["AtmosphereDispatch"];
        dispatch_runtime_t* component = _registry->BindComponent(
            node,
            atmosphere_runtime::Create(_registry));
        runtime.graph.BindSubgraph(node, &component->graph);
    }
#endif

    runtime.Destroy = [](dispatch_runtime_t& _rt, vktk::Context* _vulkan){
        ((Impl*)_rt.impl)->Destroy(_rt.Context(_vulkan));
        delete (Impl*)_rt.impl;
    };

    runtime.OnModuleScopeOpen = [](dispatch_runtime_t& _rt, vktk::Context* _vulkan){
        ((Impl*)_rt.impl)->OnModuleScopeOpen(_rt.Context(_vulkan));
    };

    runtime.OnSwapchainScopeOpen = [](dispatch_runtime_t& _rt,
                                      vktk::Context* _vulkan,
                                      vktk::Swapchain const& _swapchain){
        ((Impl*)_rt.impl)->OnSwapchainScopeOpen(_rt.Context(_vulkan), _swapchain);
    };

    runtime.UpdateBindings = [](dispatch_runtime_t& _rt,
                                vktk::Context* _vulkan,
                                dispatch_runtime_t::args_t _args){
        ((Impl*)_rt.impl)->UpdateBindings(_rt.Context(_vulkan), *(Args const*)_args);
    };

    runtime.PostSubmit = [](dispatch_runtime_t& _rt,
                            vktk::Context* _vulkan,
                            VkFence _fence){
        ((Impl*)_rt.impl)->PostSubmit(_rt.Context(_vulkan), _fence);
    };

    return runtime;
}
#endif

void Impl::Destroy(vkrg::runtime::DispatchLogic _logic)
{
    _logic.vulkan.DestroyTexture(primary_pass_color);
    _logic.vulkan.DestroyTexture(primary_pass_depth);
    _logic.vulkan.DestroyTexture(accumulated_color);
    vkDestroySampler(_logic.vulkan.device, nearest_sampler, nullptr);

    _logic.graph.DepthFirstTraversal(
        [&]
        (uint32_t, dstk::Registry::Node node) {
#if 0
            dispatch_runtime_t* runtime =
                _logic.registry.ComponentLookup<dispatch_runtime_t>(node);
            if (runtime && runtime->Destroy)
                runtime->Destroy(*runtime, &_logic.vulkan);
#endif

            vkrg::layout::RuntimeRoutines* routines =
                _logic.registry.ComponentLookup<vkrg::layout::RuntimeRoutines>(node);
            vkrg::layout::DispatchGraph** subgraph =
                _logic.registry.ComponentLookup<vkrg::layout::DispatchGraph*>(node);
            if (routines && subgraph)
            {
                vkrg::runtime::DispatchLogic subgraph_logic{
                    _logic.registry,
                    _logic.vulkan,
                    **subgraph
                };
                routines->Destroy(routines->impl, subgraph_logic);
            }

            return true;
        });
}

void Impl::OnModuleScopeOpen(vkrg::runtime::DispatchLogic _logic)
{
    _logic.GenerateStaticRuntime();
    _logic.ResetDynamicRuntime();

    VkSamplerCreateInfo sampler_create{};
    sampler_create.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    sampler_create.pNext = nullptr;
    sampler_create.flags = 0u;
    sampler_create.magFilter = VK_FILTER_NEAREST;
    sampler_create.minFilter = VK_FILTER_NEAREST;
    sampler_create.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    sampler_create.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sampler_create.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sampler_create.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sampler_create.minLod = 0.0;
    sampler_create.maxLod = 0.0;
    CHECKCALL(vkCreateSampler, _logic.vulkan.device,
              &sampler_create, nullptr, &nearest_sampler);

    _logic.graph.DepthFirstTraversal(
        [&]
        (uint32_t, dstk::Registry::Node node) {
#if 0
            dispatch_runtime_t* runtime =
                _logic.registry.ComponentLookup<dispatch_runtime_t>(node);
            if (runtime && runtime->OnModuleScopeOpen)
                runtime->OnModuleScopeOpen(*runtime, &_logic.vulkan);
#endif

            vkrg::layout::RuntimeRoutines* routines =
                _logic.registry.ComponentLookup<vkrg::layout::RuntimeRoutines>(node);
            vkrg::layout::DispatchGraph** subgraph =
                _logic.registry.ComponentLookup<vkrg::layout::DispatchGraph*>(node);
            if (routines && subgraph)
            {
                vkrg::runtime::DispatchLogic subgraph_logic{
                    _logic.registry,
                    _logic.vulkan,
                    **subgraph
                };
                routines->OnModuleScopeOpen(routines->impl, subgraph_logic);
            }

            return true;
        });
}

void Impl::OnSwapchainScopeOpen(vkrg::runtime::DispatchLogic _logic,
                                vktk::Swapchain const& _swapchain)
{
    _logic.ClearFramebufferRuntime();
    _logic.GenerateFramebufferRuntime(_swapchain.format);

    {
        _logic.vulkan.DestroyTexture(primary_pass_color);
        primary_pass_color = _logic.vulkan.CreateTexture(
            _swapchain.size.width, _swapchain.size.height, 1,
            VK_IMAGE_TYPE_2D, VK_FORMAT_R32G32B32A32_SFLOAT,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT
            | VK_IMAGE_USAGE_TRANSFER_SRC_BIT
            | VK_IMAGE_USAGE_SAMPLED_BIT
        );

        _logic.vulkan.DestroyTexture(primary_pass_depth);
        primary_pass_depth = _logic.vulkan.CreateTexture(
            _swapchain.size.width, _swapchain.size.height, 1,
            VK_IMAGE_TYPE_2D, VK_FORMAT_D32_SFLOAT,
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT
        );

        _logic.vulkan.DestroyTexture(accumulated_color);
        accumulated_color = _logic.vulkan.CreateTexture(
            _swapchain.size.width, _swapchain.size.height, 1,
            VK_IMAGE_TYPE_2D, VK_FORMAT_R32G32B32A32_SFLOAT,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT
            | VK_IMAGE_USAGE_TRANSFER_SRC_BIT
            | VK_IMAGE_USAGE_SAMPLED_BIT,
            {
                VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                VK_ACCESS_COLOR_ATTACHMENT_READ_BIT,
                VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL
            },
            [&_swapchain](void* buffer) {
                std::memset(buffer, 0,
                            _swapchain.size.width * _swapchain.size.height * 16);
            }
        );
    }

    numtk::vec2u size = { _swapchain.size.width, _swapchain.size.height };
    _logic.BindAttachments(
        _logic.graph["FramebufferDispatch"], size,
        { primary_pass_color.view, primary_pass_depth.view }
    );

    _logic.BindAttachments(
        _logic.graph["FramebufferResolve"], size,
        { accumulated_color.view }
    );


    {
        VkDescriptorImageInfo image_info{};
        image_info.sampler = nearest_sampler;
        image_info.imageView = primary_pass_color.view;
        image_info.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        VkWriteDescriptorSet desc_write = _logic.BindShaderResource(
            _logic.graph["FramebufferResolve"]["ResolvePass"],
            vkrg::layout::BindingPoint{
                .type = vkrg::layout::BindingType_Shader,
                .shader = { 0, 0 }
            },
            0,
            vkrg::bind::ShaderResources{
                .images = { image_info }
            });

        vkUpdateDescriptorSets(_logic.vulkan.device, 1, &desc_write, 0u, nullptr);
    }

    _logic.BindSwapchain(_logic.graph["FramebufferTonemap"], _swapchain);
    {
        VkDescriptorImageInfo image_info{};
        image_info.sampler = nearest_sampler;
        image_info.imageView = accumulated_color.view;
        image_info.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        VkWriteDescriptorSet desc_write = _logic.BindShaderResource(
            _logic.graph["FramebufferTonemap"]["TonemapPass"],
            vkrg::layout::BindingPoint{
                .type = vkrg::layout::BindingType_Shader,
                .shader = { 0, 0 }
            },
            0,
            vkrg::bind::ShaderResources{
                .images = { image_info }
            });

        vkUpdateDescriptorSets(_logic.vulkan.device, 1, &desc_write, 0u, nullptr);
    }

#if 0
    _logic.BindBlitCommand(
        _logic.graph["FramebufferBlit"],
        vkrg::bind::BlitCommand{
            numtk::bounds3u{
                { 0, 0, 0 }, { _swapchain.size.width, _swapchain.size.height, 1 }
            },
            numtk::bounds3u{
                { 0, 0, 0 }, { _swapchain.size.width, _swapchain.size.height, 1 }
            },
            VK_IMAGE_ASPECT_COLOR_BIT,
            VK_FILTER_NEAREST
        }
    );

    _logic.BindImage(
        _logic.graph["FramebufferBlit"],
        vkrg::layout::BindingPoint{
            .type = vkrg::layout::BindingType_BlitImage,
            .blit_slot = vkrg::layout::BlitImageSlot_Source
        },
        accumulated_color.image
    );
#endif

    _logic.BindSwapchain(_logic.graph["FramebufferScreenSpace"], _swapchain);

    _logic.graph.DepthFirstTraversal(
        [&]
        (uint32_t, dstk::Registry::Node node) {
#if 0
            dispatch_runtime_t* runtime =
                _logic.registry.ComponentLookup<dispatch_runtime_t>(node);
            if (runtime && runtime->OnSwapchainScopeOpen)
                runtime->OnSwapchainScopeOpen(*runtime, &_logic.vulkan, _swapchain);
#endif

            vkrg::layout::RuntimeRoutines* routines =
                _logic.registry.ComponentLookup<vkrg::layout::RuntimeRoutines>(node);
            vkrg::layout::DispatchGraph** subgraph =
                _logic.registry.ComponentLookup<vkrg::layout::DispatchGraph*>(node);
            if (routines && subgraph)
            {
                vkrg::runtime::DispatchLogic subgraph_logic{
                    _logic.registry,
                    _logic.vulkan,
                    **subgraph
                };
                routines->OnSwapchainScopeOpen(routines->impl, subgraph_logic, _swapchain);
            }

            return true;
        });
}

void Impl::UpdateBindings(vkrg::runtime::DispatchLogic _logic,
                          Args const& _args)
{
    auto BindSubroutineArgs = [&_logic](dstk::Registry::Node _node,
                                          vkrg::layout::RuntimeRoutines::args_t _args)
    {
        //dstk::Registry::Node node = _logic.graph["AtmosphereDispatch"];
        vkrg::layout::RuntimeRoutines* routines =
            _logic.registry.ComponentLookup<vkrg::layout::RuntimeRoutines>(_node);
        vkrg::layout::DispatchGraph** subgraph =
            _logic.registry.ComponentLookup<vkrg::layout::DispatchGraph*>(_node);

        vkrg::runtime::DispatchLogic subgraph_logic{
            _logic.registry,
            _logic.vulkan,
            **subgraph
        };
        routines->UpdateBindings(routines->impl, subgraph_logic, _args);
    };

    BindSubroutineArgs(_logic.graph["FramebufferDispatch"], &_args.voxel_field);
    BindSubroutineArgs(_logic.graph["FramebufferScreenSpace"]["GUISubpass"], &_args.gui);
    BindSubroutineArgs(_logic.graph["AtmosphereDispatch"], &_args.atmosphere);

#if 0
    {
        dispatch_runtime_t& runtime =
            *_logic.registry.ComponentLookup<dispatch_runtime_t>(
                _logic.graph["FramebufferDispatch"]);
        runtime.UpdateBindings(runtime, &_logic.vulkan, &_args.voxel_field);
    }

    {
        dispatch_runtime_t& runtime =
            *_logic.registry.ComponentLookup<dispatch_runtime_t>(
                _logic.graph["FramebufferScreenSpace"]["GUISubpass"]);
        runtime.UpdateBindings(runtime, &_logic.vulkan, &_args.gui);
    }

    {
        dispatch_runtime_t& runtime =
            *_logic.registry.ComponentLookup<dispatch_runtime_t>(
                _logic.graph["AtmosphereDispatch"]);
        runtime.UpdateBindings(runtime, &_logic.vulkan, &_args.atmosphere);
    }
#endif

    numtk::bounds2u scissor{ { 0, 0 },
                             { _args.framebuffer_size.x(), _args.framebuffer_size.y() } };
    numtk::bounds2f viewport{ { 0.f, 0.f },
                              { (float)scissor.extent.x(), (float)scissor.extent.y() } };

    _logic.BindFramebufferArea(
        _logic.graph["FramebufferDispatch"],
        { 0, scissor, viewport });

    _logic.BindFramebufferArea(
        _logic.graph["FramebufferResolve"],
        { 0, scissor, viewport });

    _logic.BindFramebufferArea(
        _logic.graph["FramebufferTonemap"], {
            _args.swapchain_index, scissor, viewport
        }
    );

    {
        _logic.BindGraphicsCommand(
            _logic.graph["FramebufferTonemap"]["TonemapPass"],
            0,
            { vkrg::bind::DispatchCommand_Draw, 3, 1 });

        float* push_constants = (float*)_logic.BindPushConstants(
            _logic.graph["FramebufferTonemap"]["TonemapPass"],
            {
                .type = vkrg::layout::BindingType_PushConstantRange,
                .push_constant_range = 0
            }, 0);
        *push_constants = _args.exposure;
        *(uint32_t*)(push_constants+1) = _args.tonemapping;
    }

#if 0
    _logic.BindImage(
        _logic.graph["FramebufferBlit"],
        vkrg::layout::BindingPoint{
            .type = vkrg::layout::BindingType_BlitImage,
            .blit_slot = vkrg::layout::BlitImageSlot_Sink
        },
        _args.swapchain_image
    );
#endif

    _logic.BindFramebufferArea(
        _logic.graph["FramebufferScreenSpace"], {
            _args.swapchain_index, scissor, viewport
        }
    );

    {
        _logic.BindGraphicsCommand(
            _logic.graph["FramebufferResolve"]["ResolvePass"],
            0,
            { vkrg::bind::DispatchCommand_Draw, 3, 1 });

        float* push_constants = (float*)_logic.BindPushConstants(
            _logic.graph["FramebufferResolve"]["ResolvePass"],
            {
                .type = vkrg::layout::BindingType_PushConstantRange,
                .push_constant_range = 0
            }, 0);
        *push_constants = 1.f / (float)(_args.progressive_frame_index + 1);
    }
}

void Impl::PostSubmit(vkrg::runtime::DispatchLogic _logic,
                      VkFence _fence)
{
    _logic.graph.DepthFirstTraversal(
        [&]
        (uint32_t, dstk::Registry::Node node) {
#if 0
            dispatch_runtime_t* runtime =
                _logic.registry.ComponentLookup<dispatch_runtime_t>(node);
            if (runtime && runtime->PostSubmit)
                runtime->PostSubmit(*runtime, &_logic.vulkan, _fence);
#endif

            vkrg::layout::RuntimeRoutines* routines =
                _logic.registry.ComponentLookup<vkrg::layout::RuntimeRoutines>(node);
            vkrg::layout::DispatchGraph** subgraph =
                _logic.registry.ComponentLookup<vkrg::layout::DispatchGraph*>(node);
            if (routines && subgraph)
            {
                vkrg::runtime::DispatchLogic subgraph_logic{
                    _logic.registry,
                    _logic.vulkan,
                    **subgraph
                };
                routines->PostSubmit(routines->impl, subgraph_logic, _fence);
            }

            return true;
        });
}

vkrg::layout::DispatchStage ProgressiveResolveStageInfo()
{
    vkrg::layout::DispatchStage output = {};
    output.name = "progressive-resolve";

    output.shaders = std::vector<vkrg::layout::ShaderStage>{
        { VK_SHADER_STAGE_VERTEX_BIT,
          vktk::Context::CompileShader_GLSLtoSPIRV(
              VK_SHADER_STAGE_VERTEX_BIT, "progressive-resolve_vertex",
              { "#version 450",
                #include "shaders/full_screen.vert.h"
              }
          )
        },
        { VK_SHADER_STAGE_FRAGMENT_BIT,
          vktk::Context::CompileShader_GLSLtoSPIRV(
              VK_SHADER_STAGE_FRAGMENT_BIT, "progressive-resolve_fragment",
              { "#version 450",
                "layout(location = 0) in vec3 iFS_csPosition;"
                "layout(location = 0) out vec4 oFS_color;"
                "layout(set = 0, binding = 0) uniform sampler2D framebuffer;"
                "layout(push_constant, std430) uniform PushConstant {"
                "float sample_weight;"
                "};"
                "void main() {"
                "oFS_color = vec4(texelFetch(framebuffer, ivec2(gl_FragCoord.xy), 0).xyz, sample_weight);"
                "}"
              }
          )
        }
    };

    output.invocation_count = 1;
    output.binding_groups.push_back(vkrg::layout::StageBindingGroup{
        {
            { VK_SHADER_STAGE_FRAGMENT_BIT, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
              0, 1 }
        }
    });

    output.push_constants.push_back(vkrg::layout::PushConstantRange{
        VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(float) }
    );

    output.graphics.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    output.graphics.blend_states.push_back(vktk::Context::BlendState{
        VK_TRUE,
        VK_BLEND_FACTOR_SRC_ALPHA,
        VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        VK_BLEND_OP_ADD
    });

    return output;
}

vkrg::layout::DispatchStage TonemapStageInfo()
{
    vkrg::layout::DispatchStage output = {};
    output.name = "tonemap";

    output.shaders = std::vector<vkrg::layout::ShaderStage>{
        { VK_SHADER_STAGE_VERTEX_BIT,
          vktk::Context::CompileShader_GLSLtoSPIRV(
              VK_SHADER_STAGE_VERTEX_BIT, "tonemap_vertex",
              { "#version 450",
                #include "shaders/full_screen.vert.h"
              }
          )
        },
        { VK_SHADER_STAGE_FRAGMENT_BIT,
          vktk::Context::CompileShader_GLSLtoSPIRV(
              VK_SHADER_STAGE_FRAGMENT_BIT, "tonemap_fragment",
              { "#version 450",
                "layout(location = 0) in vec3 iFS_csPosition;"
                "layout(location = 0) out vec4 oFS_color;"
                "layout(set = 0, binding = 0) uniform sampler2D framebuffer;"
                "layout(push_constant, std430) uniform PushConstant {"
                "float exposure;"
                "uint formula;"
                "};"

                R"(
  float startCompression = 0.8 - 0.04;
  float desaturation = 0.15;

  vec3 CommerceToneMapping( vec3 color ) {
    float x = min(color.r, min(color.g, color.b));
    float offset = x < 0.08 ? x - 6.25 * x * x : 0.04;
    color -= offset;

    float peak = max(color.r, max(color.g, color.b));
    if (peak < startCompression) return color;

    float d = 1. - startCompression;
    float newPeak = 1. - d * d / (peak + d - startCompression);
    color *= newPeak / peak;

    float g = 1. - 1. / (desaturation * (peak - newPeak) + 1.);
    return mix(color, newPeak * vec3(1, 1, 1), g);
  }
)"

                "void main() {"
                "vec3 source = texelFetch(framebuffer, ivec2(gl_FragCoord.xy), 0).xyz;"

                "if (formula == 0)"
                "oFS_color = vec4(source / exposure, 1.0);"

                "if (formula == 1) {"
                "vec3 post = vec3(1.0) - exp(-(source / exposure));"
                "oFS_color = vec4(post, 1.0);"
                "}"

                "if (formula == 2)"
                "oFS_color = vec4(CommerceToneMapping(source / exposure), 1.0);"

                "}"
              }
          )
        }
    };

    output.invocation_count = 1;
    output.binding_groups.push_back(vkrg::layout::StageBindingGroup{
        {
            { VK_SHADER_STAGE_FRAGMENT_BIT, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
              0, 1 }
        }
    });

    output.push_constants.push_back(vkrg::layout::PushConstantRange{
        VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(float) + sizeof(uint32_t) }
    );

    output.graphics.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    return output;
}

vkrg::layout::DispatchGraph RenderGraph(dstk::Registry& _registry)
{
    vkrg::layout::DispatchGraph graph{ &_registry };

    {
        graph.BindSubgraph("AtmosphereDispatch", atmosphere_runtime::RenderGraph(_registry));
        _registry.BindComponent(graph["AtmosphereDispatch"], atmosphere_runtime::Routines());
    }

#if 0
    {
        dstk::Registry::Node node = graph["AtmosphereDispatch"];
        dispatch_runtime_t* component =
            _registry.BindComponent(node,
                                    atmosphere_runtime::Create(&_registry));
        graph.BindSubgraph(node, &component->graph);
    }
#endif

    _registry.BindComponent(graph["FramebufferDispatch"], vkrg::layout::DispatchPass{
        .mode = vkrg::layout::DispatchMode_Graphics,
        .graphics = {
            .attachments = {
                {
                    VK_IMAGE_TYPE_2D, VK_FORMAT_R32G32B32A32_SFLOAT,
                    numtk::vec4f{ 0.f, 1.f, 1.f, 0.f }
                },
                {
                    VK_IMAGE_TYPE_2D, VK_FORMAT_D32_SFLOAT,
                    vkrg::layout::ClearValue{ 1.f, 0u }
                }
            }
        }
    });

    {
        graph.BindSubgraph("FramebufferDispatch", voxel_field_runtime::RenderGraph(_registry));
        _registry.BindComponent(graph["FramebufferDispatch"], voxel_field_runtime::Routines());
    }

    _registry.BindComponent(graph.MakeEdge("AtmosphereDispatch", "FramebufferDispatch"),
                            vkrg::layout::EdgeBindings{
                                vkrg::layout::EdgeType_Image,
                                vkrg::layout::BindingPoint{
                                    .type = vkrg::layout::BindingType_Framebuffer,
                                    .node_override = graph["AtmosphereDispatch"]["IrPass"],
                                    .attachment_index = 0
                                },
                                vkrg::layout::BindingPoint{
                                    .type = vkrg::layout::BindingType_Shader,
                                    .node_override = graph["FramebufferDispatch"]["SparseRegion"],
                                    .shader = { 0, 2 }
                                }
                            });

    _registry.BindComponent(graph.MakeEdge("AtmosphereDispatch", "FramebufferDispatch"),
                            vkrg::layout::EdgeBindings{
                                vkrg::layout::EdgeType_Image,
                                vkrg::layout::BindingPoint{
                                    .type = vkrg::layout::BindingType_Framebuffer,
                                    .node_override = graph["AtmosphereDispatch"]["IrPass"],
                                    .attachment_index = 1
                                },
                                vkrg::layout::BindingPoint{
                                    .type = vkrg::layout::BindingType_Shader,
                                    .node_override = graph["FramebufferDispatch"]["SparseRegion"],
                                    .shader = { 0, 2 }
                                }
                            });

    _registry.BindComponent(graph.MakeEdge("AtmosphereDispatch", "FramebufferDispatch"),
                            vkrg::layout::EdgeBindings{
                                vkrg::layout::EdgeType_Image,
                                vkrg::layout::BindingPoint{
                                    .type = vkrg::layout::BindingType_Framebuffer,
                                    .node_override = graph["AtmosphereDispatch"]["TrPass"],
                                    .attachment_index = 0
                                },
                                vkrg::layout::BindingPoint{
                                    .type = vkrg::layout::BindingType_Shader,
                                    .node_override = graph["FramebufferDispatch"]["SparseRegion"],
                                    .shader = { 0, 3 }
                                }
                            });

    _registry.BindComponent(graph["FramebufferResolve"], vkrg::layout::DispatchPass{
        .mode = vkrg::layout::DispatchMode_Graphics,
        .graphics = {
            .attachments = {
                { VK_IMAGE_TYPE_2D, VK_FORMAT_R32G32B32A32_SFLOAT,
                  numtk::vec4f{ 0.f, 0.f, 0.f, 0.f },
                  VK_ATTACHMENT_LOAD_OP_LOAD,
                  VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
                }
            }
        }
    });
    graph.MakeSubgraph("FramebufferResolve");
    _registry.BindComponent(graph["FramebufferResolve"]["ResolvePass"],
                            ProgressiveResolveStageInfo());

    _registry.BindComponent(graph.MakeEdge("FramebufferDispatch", "FramebufferResolve"),
                            vkrg::layout::EdgeBindings{
                                vkrg::layout::EdgeType_Image,
                                vkrg::layout::BindingPoint{
                                    .type = vkrg::layout::BindingType_Framebuffer,
                                    .attachment_index = 0
                                },
                                vkrg::layout::BindingPoint{
                                    .type = vkrg::layout::BindingType_Shader,
                                    .node_override = graph["FramebufferResolve"]["ResolvePass"],
                                    .shader = { 0, 0 }
                                }
                            });


    _registry.BindComponent(graph["FramebufferTonemap"], vkrg::layout::DispatchPass{
        .mode = vkrg::layout::DispatchMode_Graphics,
        .graphics = {
            .attachments = {
                {
                    VK_IMAGE_TYPE_2D, VK_FORMAT_B8G8R8A8_SRGB,
                    numtk::vec4f::Constant(0.f), VK_ATTACHMENT_LOAD_OP_LOAD,
                    VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
                },
            }
        }
    });

    graph.MakeSubgraph("FramebufferTonemap");
    _registry.BindComponent(graph["FramebufferTonemap"]["TonemapPass"],
                            TonemapStageInfo());

    _registry.BindComponent(graph.MakeEdge("FramebufferResolve", "FramebufferTonemap"),
                            vkrg::layout::EdgeBindings{
                                vkrg::layout::EdgeType_Image,
                                vkrg::layout::BindingPoint{
                                    .type = vkrg::layout::BindingType_Framebuffer,
                                    .attachment_index = 0
                                },
                                vkrg::layout::BindingPoint{
                                    .type = vkrg::layout::BindingType_Shader,
                                    .node_override = graph["FramebufferTonemap"]["TonemapPass"],
                                    .shader = { 0, 0 }
                                }
                            });

    _registry.BindComponent(graph.MakeWeakEdge("FramebufferTonemap", "FramebufferResolve"),
                            vkrg::layout::EdgeBindings{
                                vkrg::layout::EdgeType_Image,
                                vkrg::layout::BindingPoint{
                                    .type = vkrg::layout::BindingType_Shader,
                                    .node_override = graph["FramebufferTonemap"]["TonemapPass"],
                                    .shader = { 0, 0 }
                                },
                                vkrg::layout::BindingPoint{
                                    .type = vkrg::layout::BindingType_Framebuffer,
                                    .attachment_index = 0
                                }
                            });

#if 0
    _registry.BindComponent(graph["FramebufferBlit"], vkrg::layout::NodeTag_BlitImage);
    _registry.BindComponent(graph.MakeEdge("FramebufferResolve", "FramebufferBlit"),
                            vkrg::layout::EdgeBindings{
                                vkrg::layout::EdgeType_Image,
                                vkrg::layout::BindingPoint{
                                    .type = vkrg::layout::BindingType_Framebuffer,
                                    .attachment_index = 0
                                },
                                vkrg::layout::BindingPoint{
                                    .type = vkrg::layout::BindingType_BlitImage,
                                    .blit_slot = vkrg::layout::BlitImageSlot_Source
                                }
                            });

    _registry.BindComponent(graph.MakeWeakEdge("FramebufferBlit", "FramebufferResolve"),
                            vkrg::layout::EdgeBindings{
                                vkrg::layout::EdgeType_Image,
                                vkrg::layout::BindingPoint{
                                    .type = vkrg::layout::BindingType_BlitImage,
                                    .blit_slot = vkrg::layout::BlitImageSlot_Source
                                },
                                vkrg::layout::BindingPoint{
                                    .type = vkrg::layout::BindingType_Framebuffer,
                                    .attachment_index = 0
                                }
                            });

    _registry.BindComponent(graph["swapchain_input"], vkrg::layout::NodeTag_Input);
    _registry.BindComponent(graph.MakeEdge("swapchain_input", "FramebufferBlit"),
                            vkrg::layout::EdgeBindings{
                                vkrg::layout::EdgeType_Image,
                                {},
                                vkrg::layout::BindingPoint{
                                    .type = vkrg::layout::BindingType_BlitImage,
                                    .blit_slot = vkrg::layout::BlitImageSlot_Sink
                                }
                            });
#endif

    _registry.BindComponent(graph["FramebufferScreenSpace"], vkrg::layout::DispatchPass{
        .mode = vkrg::layout::DispatchMode_Graphics,
        .graphics = {
            .attachments = {
                {
                    VK_IMAGE_TYPE_2D, VK_FORMAT_B8G8R8A8_SRGB,
                    numtk::vec4f::Constant(0.f), VK_ATTACHMENT_LOAD_OP_LOAD,
                    VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
                },
                {
                    VK_IMAGE_TYPE_2D, VK_FORMAT_D32_SFLOAT,
                    vkrg::layout::ClearValue{ 1.f, 0u }
                }
            }
        }
    });

    {
        vkrg::layout::DispatchGraph& subpasses = graph.MakeSubgraph("FramebufferScreenSpace");
        subpasses.BindSubgraph("GUISubpass", gui_runtime::RenderGraph(_registry));
        _registry.BindComponent(subpasses["GUISubpass"], gui_runtime::Routines());
    }

#if 0
    _registry.BindComponent(graph.MakeEdge("FramebufferBlit", "FramebufferScreenSpace"),
                            vkrg::layout::EdgeBindings{
                                vkrg::layout::EdgeType_Image,
                                vkrg::layout::BindingPoint{
                                    .type = vkrg::layout::BindingType_BlitImage,
                                    .blit_slot = vkrg::layout::BlitImageSlot_Sink
                                },
                                vkrg::layout::BindingPoint{
                                    .type = vkrg::layout::BindingType_Framebuffer,
                                    .attachment_index = 0
                                }
                            });
#endif

    _registry.BindComponent(graph.MakeEdge("FramebufferTonemap", "FramebufferScreenSpace"),
                            vkrg::layout::EdgeBindings{
                                vkrg::layout::EdgeType_Image,
                                vkrg::layout::BindingPoint{
                                    .type = vkrg::layout::BindingType_Framebuffer,
                                    .attachment_index = 0
                                },
                                vkrg::layout::BindingPoint{
                                    .type = vkrg::layout::BindingType_Framebuffer,
                                    .attachment_index = 0
                                }
                            });

    _registry.BindComponent(graph["present"], vkrg::layout::NodeTag_Present);
    _registry.BindComponent(graph.MakeEdge("FramebufferScreenSpace", "present"),
                            vkrg::layout::EdgeBindings{
                                vkrg::layout::EdgeType_Image,
                                vkrg::layout::BindingPoint{
                                    .type = vkrg::layout::BindingType_Framebuffer,
                                    .attachment_index = 0
                                },
                                {}
                            });

    return graph;
}

} // namespace progressive_runtime
