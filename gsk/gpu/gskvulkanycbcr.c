#include "config.h"

#include "gskvulkanycbcrprivate.h"

#include "gskgpucacheprivate.h"
#include "gskgpucachedprivate.h"

struct _GskVulkanYcbcr
{
  GskGpuCached parent;

  int ref_count;

  VkFormat vk_format;
  VkFormatFeatureFlags vk_features;
  VkComponentMapping vk_components;
  VkSamplerYcbcrModelConversion vk_ycbcr_model;
  VkSamplerYcbcrRange vk_ycbcr_range;

  VkSamplerYcbcrConversion vk_conversion;
  VkSampler vk_sampler;
  VkDescriptorSetLayout vk_descriptor_set_layout;
  VkPipelineLayout vk_pipeline_layouts[2];
};

static guint
gsk_vulkan_ycbcr_hash (gconstpointer data)
{
  const GskVulkanYcbcr *self = data;

  return ((self->vk_components.r << 29) |
          (self->vk_components.g << 26) |
          (self->vk_components.b << 23) |
          (self->vk_components.a << 20) |
          (self->vk_ycbcr_model << 17) |
          (self->vk_ycbcr_range << 16)) ^
         self->vk_features ^
         self->vk_format;
}

static gboolean
gsk_vulkan_ycbcr_equal (gconstpointer data1,
                        gconstpointer data2)
{
  const GskVulkanYcbcr *ycbcr1 = data1;
  const GskVulkanYcbcr *ycbcr2 = data2;

  return ycbcr1->vk_format == ycbcr2->vk_format &&
         ycbcr1->vk_features == ycbcr2->vk_features &&
         ycbcr1->vk_components.r == ycbcr2->vk_components.r && 
         ycbcr1->vk_components.g == ycbcr2->vk_components.g && 
         ycbcr1->vk_components.b == ycbcr2->vk_components.b && 
         ycbcr1->vk_components.a == ycbcr2->vk_components.a && 
         ycbcr1->vk_ycbcr_model == ycbcr2->vk_ycbcr_model &&
         ycbcr1->vk_ycbcr_range == ycbcr2->vk_ycbcr_range;
}

static void
gsk_vulkan_ycbcr_finalize (GskGpuCached *cached)
{
  GskGpuCachePrivate *priv = gsk_gpu_cache_get_private (cached->cache);
  GskVulkanYcbcr *self = (GskVulkanYcbcr *) cached;
  GskGpuCache *cache = cached->cache;
  GskVulkanDevice *device;
  VkDevice vk_device;

  device = GSK_VULKAN_DEVICE (gsk_gpu_cache_get_device (cache));
  vk_device = gsk_vulkan_device_get_vk_device (device);

  g_assert (self->ref_count == 0);

  g_hash_table_remove (priv->ycbcr_cache, self);

  vkDestroySampler (vk_device, self->vk_sampler, NULL);
  vkDestroySamplerYcbcrConversion (vk_device, self->vk_conversion, NULL);
  vkDestroyDescriptorSetLayout (vk_device, self->vk_descriptor_set_layout, NULL);
  vkDestroyPipelineLayout (vk_device, self->vk_pipeline_layouts[0], NULL);
  vkDestroyPipelineLayout (vk_device, self->vk_pipeline_layouts[1], NULL);
}

static gboolean
gsk_vulkan_ycbcr_should_collect (GskGpuCached *cached,
                                 gint64        cache_timeout,
                                 gint64        timestamp)
{
  GskVulkanYcbcr *self = (GskVulkanYcbcr *) cached;

  if (self->ref_count > 0)
    return FALSE;

  return gsk_gpu_cached_is_old (cached, cache_timeout, timestamp);
}

static const GskGpuCachedClass GSK_VULKAN_YCBCR_CLASS =
{
  sizeof (GskVulkanYcbcr),
  "Vulkan Ycbcr",
  FALSE,
  gsk_gpu_cached_print_no_stats,
  gsk_vulkan_ycbcr_finalize,
  gsk_vulkan_ycbcr_should_collect
};

void
gsk_vulkan_ycbcr_init_cache (GskGpuCache *cache)
{
  GskGpuCachePrivate *priv = gsk_gpu_cache_get_private (cache);

  priv->ycbcr_cache = g_hash_table_new (gsk_vulkan_ycbcr_hash, gsk_vulkan_ycbcr_equal);
}

void
gsk_vulkan_ycbcr_finish_cache (GskGpuCache *cache)
{
  GskGpuCachePrivate *priv = gsk_gpu_cache_get_private (cache);

  g_assert (g_hash_table_size (priv->ycbcr_cache) == 0);
  g_hash_table_unref (priv->ycbcr_cache);
}

gboolean
gsk_vulkan_ycbcr_is_supported (VkFormatFeatureFlags vk_features)
{
  /* If neither VK_FORMAT_FEATURE_COSITED_CHROMA_SAMPLES_BIT nor VK_FORMAT_FEATURE_MIDPOINT_CHROMA_SAMPLES_BIT is set,
   * the application must not define a sampler Y′CBCR conversion using this format as a source.
   */
  if (!(vk_features & (VK_FORMAT_FEATURE_COSITED_CHROMA_SAMPLES_BIT | VK_FORMAT_FEATURE_MIDPOINT_CHROMA_SAMPLES_BIT)))
    return FALSE;

  return TRUE;
}

static VkChromaLocation
gsk_vulkan_ycbcr_get_best_vk_chroma (VkFormatFeatureFlags vk_features)
{
  if (vk_features & VK_FORMAT_FEATURE_COSITED_CHROMA_SAMPLES_BIT)
    {
      return VK_CHROMA_LOCATION_COSITED_EVEN;
    }
  else if (vk_features & VK_FORMAT_FEATURE_MIDPOINT_CHROMA_SAMPLES_BIT)
    {
      return VK_CHROMA_LOCATION_MIDPOINT;
    }
  else
    {
      /* Checked via gsk_vulkan_ycbcr_is_supported () */
      g_return_val_if_reached (VK_CHROMA_LOCATION_COSITED_EVEN);
    }
}

GskVulkanYcbcr *
gsk_vulkan_ycbcr_get (GskVulkanDevice               *device,
                      VkFormat                       vk_format,
                      VkFormatFeatureFlags           vk_features,
                      VkComponentMapping             vk_components,
                      VkSamplerYcbcrModelConversion  vk_ycbcr_model,
                      VkSamplerYcbcrRange            vk_ycbcr_range)
{
  GskGpuCache *cache = gsk_gpu_device_get_cache (GSK_GPU_DEVICE (device));
  GskGpuCachePrivate *priv = gsk_gpu_cache_get_private (cache);
  VkDevice vk_device = gsk_vulkan_device_get_vk_device (device);
  VkDescriptorSetLayout vk_image_set_layout;
  VkChromaLocation vk_chroma;
  GskVulkanYcbcr *self;

  self = g_hash_table_lookup (priv->ycbcr_cache,
                              &(GskVulkanYcbcr) {
                                .vk_format = vk_format,
                                .vk_features = vk_features,
                                .vk_components = vk_components,
                                .vk_ycbcr_model = vk_ycbcr_model,
                                .vk_ycbcr_range = vk_ycbcr_range,
                              });
  if (self)
    return self;

  /* We expect calling code to check this */
  g_assert (gsk_vulkan_ycbcr_is_supported (vk_features));

  self = gsk_gpu_cached_new (cache, &GSK_VULKAN_YCBCR_CLASS);

  self->vk_format = vk_format;
  self->vk_features = vk_features;
  self->vk_components = vk_components;
  self->vk_ycbcr_model = vk_ycbcr_model;
  self->vk_ycbcr_range = vk_ycbcr_range;

  vk_chroma = gsk_vulkan_ycbcr_get_best_vk_chroma (vk_features);
  GSK_VK_CHECK (vkCreateSamplerYcbcrConversion, vk_device,
                                                &(VkSamplerYcbcrConversionCreateInfo) {
                                                    .sType = VK_STRUCTURE_TYPE_SAMPLER_YCBCR_CONVERSION_CREATE_INFO,
                                                    .format = self->vk_format,
                                                    .ycbcrModel = self->vk_ycbcr_model,
                                                    .ycbcrRange = self->vk_ycbcr_range,
                                                    .components = self->vk_components,
                                                    .xChromaOffset = vk_chroma,
                                                    .yChromaOffset = vk_chroma,
                                                    .chromaFilter = vk_features & VK_FORMAT_FEATURE_SAMPLED_IMAGE_YCBCR_CONVERSION_LINEAR_FILTER_BIT 
                                                                  ? VK_FILTER_LINEAR : VK_FILTER_NEAREST,
                                                    .forceExplicitReconstruction = VK_FALSE
                                                },
                                                NULL,
                                                &self->vk_conversion);

  GSK_VK_CHECK (vkCreateSampler, vk_device,
                                 &(VkSamplerCreateInfo) {
                                     .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
                                     .magFilter = gsk_vulkan_ycbcr_is_filterable (self) ? VK_FILTER_LINEAR : VK_FILTER_NEAREST,
                                     .minFilter = gsk_vulkan_ycbcr_is_filterable (self) ? VK_FILTER_LINEAR : VK_FILTER_NEAREST,
                                     .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
                                     .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
                                     .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
                                     .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
                                     .borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK,
                                     .unnormalizedCoordinates = VK_FALSE,
                                     .maxAnisotropy = 1.0,
                                     .minLod = 0.0,
                                     .maxLod = 0.0f,
                                     .pNext = &(VkSamplerYcbcrConversionInfo) {
                                         .sType = VK_STRUCTURE_TYPE_SAMPLER_YCBCR_CONVERSION_INFO,
                                         .conversion = self->vk_conversion
                                     }
                                 },
                                 NULL,
                                 &self->vk_sampler);

  GSK_VK_CHECK (vkCreateDescriptorSetLayout, vk_device,
                                             &(VkDescriptorSetLayoutCreateInfo) {
                                                 .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
                                                 .bindingCount = 1,
                                                 .flags = 0,
                                                 .pBindings = (VkDescriptorSetLayoutBinding[1]) {
                                                     {
                                                         .binding = 0,
                                                         .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                                                         .descriptorCount = 3,
                                                         .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
                                                         .pImmutableSamplers = (VkSampler[3]) {
                                                             self->vk_sampler,
                                                             self->vk_sampler,
                                                             self->vk_sampler,
                                                         },
                                                     }
                                                 },
                                             },
                                             NULL,
                                             &self->vk_descriptor_set_layout);

  vk_image_set_layout = gsk_vulkan_device_get_vk_image_set_layout (device);
  self->vk_pipeline_layouts[0] = gsk_vulkan_device_create_vk_pipeline_layout (device,
                                                                              self->vk_descriptor_set_layout,
                                                                              vk_image_set_layout);
  self->vk_pipeline_layouts[1] = gsk_vulkan_device_create_vk_pipeline_layout (device,
                                                                              vk_image_set_layout,
                                                                              self->vk_descriptor_set_layout);

  g_hash_table_insert (priv->ycbcr_cache, self, self);

  return self;
}

GskVulkanYcbcr *
gsk_vulkan_ycbcr_ref (GskVulkanYcbcr *self)
{
  self->ref_count++;
  if (G_UNLIKELY (self->ref_count == 0))
    g_error ("refcount overflow");

  return self;
}

void
gsk_vulkan_ycbcr_unref (GskVulkanYcbcr *self)
{
  self->ref_count--;

  gsk_gpu_cached_use ((GskGpuCached *) self);
}

gboolean
gsk_vulkan_ycbcr_is_filterable (GskVulkanYcbcr *self)
{
  /* VK_FORMAT_FEATURE_SAMPLED_IMAGE_YCBCR_CONVERSION_SEPARATE_RECONSTRUCTION_FILTER_BIT specifies that
   * the format can have different chroma, min, and mag filters.
   */
  if (self->vk_features & VK_FORMAT_FEATURE_SAMPLED_IMAGE_YCBCR_CONVERSION_SEPARATE_RECONSTRUCTION_FILTER_BIT)
    return TRUE;

  /* VK_FORMAT_FEATURE_SAMPLED_IMAGE_YCBCR_CONVERSION_LINEAR_FILTER_BIT specifies that an application
   * can define a sampler Y′CBCR conversion using this format as a source with chromaFilter set to VK_FILTER_LINEAR.
   */
  if (self->vk_features & VK_FORMAT_FEATURE_SAMPLED_IMAGE_YCBCR_CONVERSION_LINEAR_FILTER_BIT)
    return TRUE;

  return FALSE;
}

VkSamplerYcbcrConversion
gsk_vulkan_ycbcr_get_vk_conversion (GskVulkanYcbcr *self)
{
  return self->vk_conversion;
}

VkSampler
gsk_vulkan_ycbcr_get_vk_sampler (GskVulkanYcbcr *self)
{
  return self->vk_sampler;
}

VkDescriptorSetLayout
gsk_vulkan_ycbcr_get_vk_descriptor_set_layout (GskVulkanYcbcr *self)
{
  return self->vk_descriptor_set_layout;
}

VkPipelineLayout
gsk_vulkan_ycbcr_get_vk_pipeline_layout (GskVulkanYcbcr  *self,
                                         gsize            id)
{
  g_assert (id < 2);

  return self->vk_pipeline_layouts[id];
}
