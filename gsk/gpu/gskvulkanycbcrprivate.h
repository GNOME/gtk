#pragma once

#include "gskvulkandeviceprivate.h"

#include "gdk/gdkvulkancontextprivate.h"

G_BEGIN_DECLS

void                            gsk_vulkan_ycbcr_init_cache                     (GskGpuCache                    *cache);
void                            gsk_vulkan_ycbcr_finish_cache                   (GskGpuCache                    *cache);

gboolean                        gsk_vulkan_ycbcr_is_supported                   (VkFormatFeatureFlags            vk_features);

GskVulkanYcbcr *                gsk_vulkan_ycbcr_get                            (GskVulkanDevice                *self,
                                                                                 VkFormat                        vk_format,
                                                                                 VkFormatFeatureFlags            vk_features,
                                                                                 VkComponentMapping              vk_components,
                                                                                 VkSamplerYcbcrModelConversion   vk_ycbcr_model,
                                                                                 VkSamplerYcbcrRange             vk_ycbcr_range);
                                                                         
GskVulkanYcbcr *                gsk_vulkan_ycbcr_ref                            (GskVulkanYcbcr                 *self);
void                            gsk_vulkan_ycbcr_unref                          (GskVulkanYcbcr                 *self);

gboolean                        gsk_vulkan_ycbcr_is_filterable                  (GskVulkanYcbcr                 *self);
VkSamplerYcbcrConversion        gsk_vulkan_ycbcr_get_vk_conversion              (GskVulkanYcbcr                 *self);
VkSampler                       gsk_vulkan_ycbcr_get_vk_sampler                 (GskVulkanYcbcr                 *self);
VkDescriptorSetLayout           gsk_vulkan_ycbcr_get_vk_descriptor_set_layout   (GskVulkanYcbcr                 *self);
VkPipelineLayout                gsk_vulkan_ycbcr_get_vk_pipeline_layout         (GskVulkanYcbcr                 *self,
                                                                                 gsize                           id);


G_END_DECLS
