// Pictures wider than 16:9 in the games that draw with Vulkan themselves (runtime/hle/gvk_wide.c)
#pragma once
#include "../nvn/vulkan/vk.h"

typedef struct {  // what a command buffer being recorded has bound
    uint64_t pipe, set, vb, ib;
    uint64_t vb_off, ib_off;
    VkIndexType ib_type;
    VkPipelineLayout layout;
    VkShaderStageFlags stages;
    float proj[16];
    int proj_state;   // 0: none yet, 1: to be sent before the next draw, 2: sent
    float sent;       // the factor it was sent with
    bool menu;        // a 2D background has been drawn over the whole picture
    VkViewport view;  // the game's, and what's set
    VkRect2D clip, clip_set;
    bool view_set_own;
} WideCb;

void wide_mapped(uint64_t mem, void *base);
void wide_buffer(uint64_t buf, uint64_t mem, uint64_t off);
void wide_buffer_gone(uint64_t buf);
void wide_pipelines(uint32_t n, const VkGraphicsPipelineCreateInfo *ci, const VkPipeline *made);
void wide_sets(uint32_t nw, const VkWriteDescriptorSet *w, uint32_t nc, const VkCopyDescriptorSet *k);
void wide_bind_sets(WideCb *w, uint32_t first, uint32_t n, const VkDescriptorSet *sets);
// vkCmdPushConstants: true when it's the projection, which goes out with the next draw
bool wide_push(WideCb *w, VkPipelineLayout layout, VkShaderStageFlags stages, uint32_t at, uint32_t size, const void *data);
void wide_view(WideCb *w, VkCommandBuffer cb, const VkViewport *v);
void wide_clip(WideCb *w, VkCommandBuffer cb, const VkRect2D *r);
void wide_draw(WideCb *w, VkCommandBuffer cb, bool indexed, uint32_t count, uint32_t first, int32_t vertex_offset);
extern _Atomic bool g_wide_trace;  // (debug) each 2D draw's place on the screen in the log (gvk.c LARECOMP_GVK_TRACE)
