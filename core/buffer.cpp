#include "buffer.h"


// ----------------------------------------------------------------------------------------------------
// Rendertarget Colour Buffers
//
// The storage layout of Rendertargets is described by the following:
// There is a single Image & Memory representation, but also a Framebuffer & ImageView for each image layer.
// When there are multiple layers present, first all components of a single layer are next to each other
// in memory. Should multiple layers exist, those components will repeat throughout the ImageView allocation.
// When a depth component is requested, all framebuffers will share this depth buffer. This single ImageView
// representation is located at the very last ImageView handle in component vector.

/**
 *	setup output framebuffer and allocate to satisfy given shader pipeline
 *	\param res: target frame resolution dimension type
 *	\param rp: related render pass, this defines this framebuffer as the target of the render pass result
 *	\param result_buffer: (default -1) >-1 if render pass has result defined and attaches frame
 *			indexed by this variable
 *	TODO amend
 */
void Framebuffer::setup(TargetResolution res,RenderPass* rp DEBUG_PARAMETER_DEF(string,gdname),
						FramebufferFeatures feat,s16 result_buffer)
{
	DBG_NAME(*this,gdname);

	// mipmap
	u32 __Width = g_Frame.fdims[res].extent.width;
	u32 __Height = g_Frame.fdims[res].extent.height;
	m_Mipcount = 1+floor(log2(std::max(__Width,__Height)))*!!(feat&FRAMEBUFFER_FEATURE_GENERATE_MIPMAP);

	// precalculate mip extents
	m_MipExtents.resize(m_Mipcount);
	for (u32 i=0;i<m_Mipcount;i++)
	{
		m_MipExtents[i].initialize(__Width,__Height);
		__Width *= .5f,__Height *= .5f;
	}

	// setup
	m_Features = feat;
	m_ImageCount = rp->formats.size();
	m_LayerCount = 1+5*!!(feat&FRAMEBUFFER_FEATURE_CUBED_BUFFER);

	// stride representation
	m_ComponentCount = m_ImageCount+rp->depth;
	m_LayerStride = m_ImageCount*m_LayerCount;
	m_ViewReferenceCount = m_LayerStride*m_Mipcount;
	m_FramebufferCount = m_LayerCount*m_Mipcount;
	m_ResultBuffer = result_buffer>-1;

	// allocation for framebuffer local components
	components.resize(m_ViewReferenceCount+rp->depth);
	attachment_images.resize(m_ComponentCount);
	m_AttachmentMemory.resize(m_ComponentCount);
	m_Framebuffers.resize(m_FramebufferCount);
	m_Formats = rp->formats;
	// TODO join those with appropriate cardinality (formats included)

	// setup render pass components for buffer result channels & store attributes
#ifdef VKBUILD
	if (!(feat&FRAMEBUFFER_FEATURE_SKIP_RPGEN)) _create_render_pass(rp);
	GPU_NAME(rp->render_pass,gdname+" Render Pass");

	// component definitions
	for (u8 i=0;i<rp->formats.size();i++) _define_colour_component(i,result_buffer);
	if (rp->depth) _define_depth_component();

	// create framebuffer
	for (u32 i=0;i<m_LayerCount;i++)
	{
		for (u32 j=0;j<m_Mipcount;j++)
		{
			// assemble attachments
			vector<VkImageView> __Attachments;
			for (u8 k=0;k<m_ImageCount;k++)
				__Attachments.push_back(components[j*m_LayerStride+i*m_ImageCount+k]);
			if (rp->depth) __Attachments.push_back(components[m_ViewReferenceCount]);
			// FIXME ...

			// create framebuffer
			VkFramebufferCreateInfo __FramebufferInfo = {  };
			__FramebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
			__FramebufferInfo.renderPass = rp->render_pass;
			__FramebufferInfo.width = m_MipExtents[j].extent.width;
			__FramebufferInfo.height = m_MipExtents[j].extent.height;
			__FramebufferInfo.layers = 1;
			__FramebufferInfo.attachmentCount = __Attachments.size();
			__FramebufferInfo.pAttachments = &__Attachments[0];
			VkResult __Result = vkCreateFramebuffer(g_GPU.gpu,&__FramebufferInfo,nullptr,
													&m_Framebuffers[j*m_LayerCount+i]);
			COMM_ERR_COND(__Result!=VK_SUCCESS,"could not create framebuffer");
			GPU_NAME(m_Framebuffers[i],gdname+" Framebuffer ("
					 +std::to_string(i)+'/'+std::to_string(m_LayerCount)+')'+"mip: "+std::to_string(j));
		}
	}

	// populate clear values
	m_ClearValues = vector<VkClearValue>(m_ComponentCount,g_Frame.clear_colour[CLEAR_COLOUR_FRAME]);
	if (rp->depth) m_ClearValues.back() = g_Frame.clear_colour[CLEAR_COLOUR_DEPTH];

	// setup draw info
	m_RPBeginInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
	m_RPBeginInfo.renderPass = rp->render_pass;
	m_RPBeginInfo.renderArea.offset = { 0,0 };
	m_RPBeginInfo.clearValueCount = m_ClearValues.size();
	m_RPBeginInfo.pClearValues = &m_ClearValues[0];

#else
	// join attachments
	u32 __Attachments[components.size()];
	for (u8 i=0;i<components.size();i++) __Attachments[i] = GL_COLOR_ATTACHMENT0+i;
	glDrawBuffers(components.size(),__Attachments);

	// finalize framebuffer
	glGenFramebuffers(1,&m_Buffer);
	glGenTextures(__ComponentCount,&components[0]);
#endif
}

/**
 *	setup result buffers
 *	\param rp: final render pass, this defines this framebuffer as the target of the result pass
 *	\param fbs: vector of result framebuffers to setup. should be non-initialized
 */
void Framebuffer::setup_result(RenderPass* rp,vector<Framebuffer>& fbs)
{
	fbs.resize(g_Frame.result_image_views.size());
	for (u8 i=0;i<g_Frame.result_image_views.size();i++)
	{
		fbs[i].setup(TARGET_RESOLUTION_RESULT,rp
					 DEBUG_PARAMETER((string)"Result Rendertarget "+std::to_string(i)),
					 (FramebufferFeatures)(FRAMEBUFFER_FEATURE_SKIP_RPGEN*(i>0)),i);
	}
}

/**
 *	destroys framebuffer and frees all allocated resources
 *	\note needs to be called, after shader pipeline was deleted
 */
void Framebuffer::vanish()
{
#ifdef VKBUILD
	// kill image components
	for (__fbuffer_component& p_CMP : components) g_GPU.free(p_CMP);
	for (VkDeviceMemory& p_MEM : m_AttachmentMemory) g_GPU.free(p_MEM);

	// free component memory should it have been allocated by the framebuffer. only continue free
	// for the first element for byproducts & also possible depth buffer component alongside swapchain result
	for (u32 i=m_ResultBuffer;i<attachment_images.size();i++) g_GPU.free(attachment_images[i]);

	// kill depth & framebuffer
	for (VkFramebuffer& p_FB : m_Framebuffers) g_GPU.free(p_FB);
#endif
}

/**
 *	clear buffer and start recording process
 *	TODO amend
 */
void Framebuffer::record(u32 i,u8 ml)
{
#ifdef VKBUILD
	COMM_ERR_COND(i>=m_LayerCount,"framebuffer recording was requested for a layer, that is out of range");
	m_RPBeginInfo.framebuffer = m_Framebuffers[ml*m_LayerCount+i];
	m_RPBeginInfo.renderArea.extent = m_MipExtents[ml].extent;
	vkCmdBeginRenderPass(g_GPU.acquire_graphical_command_buffer()->buffer,&m_RPBeginInfo,
						 VK_SUBPASS_CONTENTS_INLINE);
#else
	glBindFramebuffer(GL_FRAMEBUFFER,m_Buffer);
	Frame::clear();
#endif
	Frame::set_viewport(&m_MipExtents[ml]);
}

/**
 *	stop writing to the framebuffer
 */
void Framebuffer::stop()
{
#ifdef VKBUILD
	vkCmdEndRenderPass(g_GPU.acquire_graphical_command_buffer()->buffer);
#else
	glBindFramebuffer(GL_FRAMEBUFFER,0);
#endif
}

/**
 *	bind colour component to a texture channel
 *	\param channel: texture channel
 *	\param i: colour component index of rendertarget
 */
#ifndef VKBUILD
void Framebuffer::bind_colour_component(u8 channel,u8 i)
{
	Texture::set_channel(channel);
	glBindTexture(GL_TEXTURE_2D,components[i]);
}

/**
 *	bind depth component to a texture channel
 *	\param channel: texture channel
 */
void Framebuffer::bind_depth_component(u8 channel)
{
	Texture::set_channel(channel);
	glBindTexture(GL_TEXTURE_2D,components[m_DepthChannel]);
}
#endif

/**
 *	TODO
 *	NOTE should only be used if feature FRAMEBUFFER_FEATURE_CUBED_BUFFER was passed at creation
 *	NOTE received image view handle has to be freed manually before EOP
 */
#ifdef VKBUILD
VkImageView Framebuffer::generate_cubemap_handle(u32 layer)
{
	COMM_ERR_COND(m_LayerCount<2,"it is inadvisable to create a cubemap handle over a single-layer target");
	VkImageView __Out;

	// create cubemap handle
	VkImageViewCreateInfo __CubemapViewInfo = {  };
	__CubemapViewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
	__CubemapViewInfo.image = attachment_images[layer];
	__CubemapViewInfo.viewType = VK_IMAGE_VIEW_TYPE_CUBE;
	__CubemapViewInfo.format = g_GPU.formats[m_Formats[layer]];
	__CubemapViewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	__CubemapViewInfo.subresourceRange.baseMipLevel = 0;
	__CubemapViewInfo.subresourceRange.levelCount = m_Mipcount;
	__CubemapViewInfo.subresourceRange.baseArrayLayer = 0;
	__CubemapViewInfo.subresourceRange.layerCount = m_LayerCount;
	__CubemapViewInfo.components = {
		.r = VK_COMPONENT_SWIZZLE_IDENTITY,
		.g = VK_COMPONENT_SWIZZLE_IDENTITY,
		.b = VK_COMPONENT_SWIZZLE_IDENTITY,
		.a = VK_COMPONENT_SWIZZLE_IDENTITY,
	};
	vkCreateImageView(g_GPU.gpu,&__CubemapViewInfo,nullptr,&__Out);
	return __Out;
}
#endif

/**
 *	TODO
 */
constexpr u8 CAPTURE_CHANNELS = 4;
void Framebuffer::memory_readback_export(const char* path,u8 ch,u8 ml)
{
	u32 __Width = m_MipExtents[ml].extent.width;
	u32 __Height = m_MipExtents[ml].extent.height;
	size_t __MemSize = __Width*__Height*CAPTURE_CHANNELS;

	// create staging buffer to receive readback info on host
	VkBuffer __StagingBuffer;
	VkDeviceMemory __StagingMemory;
	g_GPU.generate_buffer(
			__StagingBuffer,__StagingMemory,__MemSize*m_LayerCount,VK_BUFFER_USAGE_TRANSFER_DST_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
	GPU_NAME(__StagingBuffer,"Memory Readback Staging Buffer");
	GPU_NAME(__StagingMemory,"Memory Readback Staging Memory");

	// copy all layer information into the staging buffer
	for (u32 i=0;i<m_LayerCount;i++)
	{
		VkBufferImageCopy __Region = {  };
		__Region.bufferOffset = __MemSize*i;
		__Region.bufferRowLength = 0;
		__Region.bufferImageHeight = 0;
		__Region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		__Region.imageSubresource.mipLevel = ml;
		__Region.imageSubresource.layerCount = 1;
		__Region.imageSubresource.baseArrayLayer = i;
		__Region.imageOffset = { 0,0,0 };
		__Region.imageExtent = { __Width,__Height,1 };
		vkCmdCopyImageToBuffer(g_GPU.acquire_graphical_command_buffer()->buffer,attachment_images[ch],
							   VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,__StagingBuffer,1,&__Region);
	}

	// submit & wait for transfer execution
	g_Frame.update();
	g_GPU.expect_idle();
	g_Frame.clear();

	// iterate cube capture faces
	std::filesystem::path __OutDir(path);
	for (u32 i=0;i<m_LayerCount;i++)
	{
		// acquire data location
		u8* p_Data;
		vkMapMemory(g_GPU.gpu,__StagingMemory,i*__MemSize,__MemSize,0,(void**)&p_Data);

		// convert gpu result brga colour format to rgba for texture file output
		for (size_t j=0;j<__MemSize;j+=CAPTURE_CHANNELS)
		{
			u8 __B = p_Data[j];
			p_Data[j] = p_Data[j+2];
			p_Data[j+2] = __B;
		}

		// write & move on
		stbi__flip_vertically_on_write = true;
		stbi_write_jpg((__OutDir.parent_path()/__OutDir.stem().concat(Cubemap::COMPONENT_TEXTURE_NAMING[i]))
							.concat(__OutDir.extension().string()).c_str(),__Width,__Height,
					   CAPTURE_CHANNELS,(void*)p_Data,100);
		vkUnmapMemory(g_GPU.gpu,__StagingMemory);
		// FIXME will not work for layerCount > 6
		// TODO also implement for png rather, but this is used to make it compatible with test out, which
		//		should be fixed for the same reason. the fish rots from the tail this time!
	}

	// cleanup
	g_GPU.free(__StagingBuffer);
	g_GPU.free(__StagingMemory);
}

/**
 *	intialize render pass
 *	\param rp: related render pass will be generated tailored to the stored specifics
 */
void Framebuffer::_create_render_pass(RenderPass* rp)
{
	vector<VkAttachmentDescription> __AttachDesc = vector<VkAttachmentDescription>(m_ComponentCount);
	vector<VkAttachmentReference> __AttachRef = vector<VkAttachmentReference>(m_ComponentCount);
	for (u8 i=0;i<m_ImageCount;i++)
	{
		// specify colour component
		__AttachDesc[i] = {  };
		__AttachDesc[i].format = g_GPU.formats[rp->formats[i]];
		__AttachDesc[i].samples = VK_SAMPLE_COUNT_1_BIT;
		__AttachDesc[i].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
		__AttachDesc[i].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		__AttachDesc[i].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		__AttachDesc[i].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		__AttachDesc[i].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		if (m_ResultBuffer) __AttachDesc[i].finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
		else if (m_Features&FRAMEBUFFER_FEATURE_BUFFER_READBACK)
			__AttachDesc[i].finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
		else __AttachDesc[i].finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

		// specify fragment output location
		__AttachRef[i] = {  };
		__AttachRef[i].attachment = i;
		__AttachRef[i].layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
	}

	// setup render pass depth component
	if (rp->depth)
	{
		// specify colour component
		__AttachDesc[m_ImageCount] = {  };
		__AttachDesc[m_ImageCount].format = g_GPU.formats[GPU_BUFFER_FORMAT_DEPTH];
		__AttachDesc[m_ImageCount].samples = VK_SAMPLE_COUNT_1_BIT;
		__AttachDesc[m_ImageCount].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
		__AttachDesc[m_ImageCount].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		__AttachDesc[m_ImageCount].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;  // TODO enable/disable
		__AttachDesc[m_ImageCount].stencilStoreOp = VK_ATTACHMENT_STORE_OP_STORE;
		__AttachDesc[m_ImageCount].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		__AttachDesc[m_ImageCount].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

		// specify fragment output location
		__AttachRef[m_ImageCount] = {  };
		__AttachRef[m_ImageCount].attachment = m_ImageCount;
		__AttachRef[m_ImageCount].layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
	}

	// specify graphical subpass
	VkSubpassDescription __SubpassDesc = {  };
	__SubpassDesc.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
	__SubpassDesc.colorAttachmentCount = m_ImageCount;
	__SubpassDesc.pColorAttachments = &__AttachRef[0];
	__SubpassDesc.pDepthStencilAttachment = (rp->depth) ? &__AttachRef[m_ImageCount] : nullptr;

	// subpass dependency
	// this will prevent write hazards for WRITE_AFTER_READ so it is necessary for correct sync
	VkSubpassDependency __SubpassDependency = {  };
	__SubpassDependency.srcSubpass = VK_SUBPASS_EXTERNAL;
	__SubpassDependency.dstSubpass = 0;
	__SubpassDependency.srcStageMask
			= VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
	__SubpassDependency.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
	__SubpassDependency.dstStageMask
			= VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
	__SubpassDependency.dstAccessMask
			= VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT|(rp->depth*VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);

	// render pass creation
	VkRenderPassCreateInfo __RPInfo = {  };
	__RPInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
	__RPInfo.attachmentCount = m_ComponentCount;
	__RPInfo.pAttachments = &__AttachDesc[0];
	__RPInfo.subpassCount = 1;
	__RPInfo.pSubpasses = &__SubpassDesc;
	__RPInfo.dependencyCount = 1;
	__RPInfo.pDependencies = &__SubpassDependency;
	VkResult __Result = vkCreateRenderPass(g_GPU.gpu,&__RPInfo,nullptr,&rp->render_pass);
}

/**
 *	setup framebuffer component image
 *	\param img: target image
 *	\param dim: frame dimension info, passed from framebuffer
 *	\param format: colourspace format
 *	\param usage: framebuffer component purpose (colour/depth)
 *	TODO amend
 */
inline void _generate_framebuffer_image(VkImage* img,FrameDimensions dim,VkFormat format,
										VkImageUsageFlags usage,u32 layers,u32 mipcount)
{
	VkImageCreateInfo __ImageInfo = {  };
	__ImageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
	__ImageInfo.imageType = VK_IMAGE_TYPE_2D;
	__ImageInfo.extent.width = dim.extent.width;
	__ImageInfo.extent.height = dim.extent.height;
	__ImageInfo.extent.depth = 1;
	__ImageInfo.mipLevels = mipcount;
	__ImageInfo.arrayLayers = layers;
	__ImageInfo.format = format;
	__ImageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
	__ImageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	__ImageInfo.usage = usage;
	__ImageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	__ImageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
	__ImageInfo.flags = 0|(VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT*(layers==6));
	VkResult __Result = vkCreateImage(g_GPU.gpu,&__ImageInfo,nullptr,img);
	COMM_ERR_COND(__Result!=VK_SUCCESS,"failed to create framebuffer component, image generation failed");
}
// TODO at this point, just prefix these helper functions

/**
 *	setup framebuffer component image view
 *	\param imgview: target image view
 *	\param img: correlating component image
 *	\param format: colourspace format
 *	\param aspect: included image aspects
 */
inline void _generate_framebuffer_image_views(VkImageView* imgview,VkImage img,VkFormat format,
											  VkImageAspectFlags aspect,u8 cmp,u32 layers,u32 miplevels)
{
	for (u32 i=0;i<layers;i++)
	{
		for (u32 j=0;j<miplevels;j++)
		{
			VkImageViewCreateInfo __ImageViewInfo = {  };
			__ImageViewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
			__ImageViewInfo.image = img;
			__ImageViewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
			__ImageViewInfo.format = format;
			__ImageViewInfo.subresourceRange.aspectMask = aspect;
			__ImageViewInfo.subresourceRange.baseMipLevel = j;
			__ImageViewInfo.subresourceRange.levelCount = 1;
			__ImageViewInfo.subresourceRange.baseArrayLayer = i;
			__ImageViewInfo.subresourceRange.layerCount = 1;
			__ImageViewInfo.components = {
				.r = VK_COMPONENT_SWIZZLE_IDENTITY,
				.g = VK_COMPONENT_SWIZZLE_IDENTITY,
				.b = VK_COMPONENT_SWIZZLE_IDENTITY,
				.a = VK_COMPONENT_SWIZZLE_IDENTITY,
			};

			// to avoid confusion: this implementation is actually of pointer arithmetical nature & not
			// questionable at all. the passed imgview already is indexed and so the layer & component offsets
			// DO NOT have to be added when indexing the imgview array/pointer! so this might seem to result
			// in some 0 values, but thats by design.
			VkResult __Result = vkCreateImageView(g_GPU.gpu,&__ImageViewInfo,nullptr,
												  &imgview[j*layers*cmp+i*cmp]);
			COMM_ERR_COND(__Result!=VK_SUCCESS,"framebuffer component image view creation failed");
		}
	}
}

/**
 *	helper for colour component definition, allowed as many as the constructor has allocated
 *	\param i: frambuffer component index, should be i<n for n prealloc by pipeline (unlikely to break)
 *	\param rb: passed down result buffer index, -1 if no result buffer linked at setup
 */
inline void Framebuffer::_define_colour_component(u8 i,s16 rb)
{
#ifdef VKBUILD
	// handle case, when framebuffer result is final presentation frame
	if (m_ResultBuffer)
	{
		COMM_ERR_COND(m_LayerCount>1,"multilayered buffer not allowed for result target");
		COMM_ERR_COND(rb<0,"result attachment defined but no buffer id given");
		attachment_images[i] = g_Frame.result_images[rb];
		components[i] = g_Frame.result_image_views[rb];
		return;
	}

	// allocate image, view & vram
	VkFormat __Format = g_GPU.formats[m_Formats[i]];
	_generate_framebuffer_image(
			&attachment_images[i],m_MipExtents[0],__Format,
			VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT
			|VK_IMAGE_USAGE_TRANSFER_SRC_BIT*(!!(m_Features&FRAMEBUFFER_FEATURE_BUFFER_READBACK)),
			m_LayerCount,m_Mipcount);
	g_GPU.allocate_vram(m_AttachmentMemory[i],attachment_images[i]);
	vkBindImageMemory(g_GPU.gpu,attachment_images[i],m_AttachmentMemory[i],0);
	_generate_framebuffer_image_views(&components[i],attachment_images[i],__Format,VK_IMAGE_ASPECT_COLOR_BIT,
									  m_ImageCount,m_LayerCount,m_Mipcount);

	// debug naming
	GPU_NAME(attachment_images[i],DEBUG_NAME+" Attachment Image "+std::to_string(i));
	GPU_NAME(components[i],DEBUG_NAME+" Attachment Image View "+std::to_string(i));
	GPU_NAME(m_AttachmentMemory[i],DEBUG_NAME+" Attachment Memory "+std::to_string(i));
	// TODO name all image views, its now not longer a 1:1 relationship

#else
	glBindTexture(GL_TEXTURE_2D,components[i]);
	glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA+0x6f12*fbuffer,
				 pm_FrameDimension->width,pm_FrameDimension->height,0,GL_RGBA,GL_UNSIGNED_INT+spfbuffer,NULL);
	Texture::set_texture_parameter_nearest_unfiltered();
	glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0+i,GL_TEXTURE_2D,components[i],0);
	// TODO abstract sp info for gl version & then typeswitch for each build
#endif
}

/**
 *	helper for depth component definition, only a single one per framebuffer allowed for obvious reasons
 */
inline void Framebuffer::_define_depth_component()
{
#ifdef VKBUILD
	// depth component setup
	_generate_framebuffer_image(
			&attachment_images[m_ImageCount],m_MipExtents[0],g_GPU.formats[GPU_BUFFER_FORMAT_DEPTH],
			VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,m_LayerCount,1);
	g_GPU.allocate_vram(m_AttachmentMemory[m_ImageCount],attachment_images[m_ImageCount]);
	vkBindImageMemory(g_GPU.gpu,attachment_images[m_ImageCount],m_AttachmentMemory[m_ImageCount],0);
	_generate_framebuffer_image_views(&components[m_ViewReferenceCount],attachment_images[m_ImageCount],
									  g_GPU.formats[GPU_BUFFER_FORMAT_DEPTH],VK_IMAGE_ASPECT_DEPTH_BIT,
									  m_ViewReferenceCount,1,1);

	// debug naming
	GPU_NAME(attachment_images[m_ImageCount],DEBUG_NAME+" Depth Image");
	GPU_NAME(components[m_ViewReferenceCount],DEBUG_NAME+" Depth Image View");
	GPU_NAME(m_AttachmentMemory[m_ImageCount],DEBUG_NAME+" Depth Memory");

#else
	glGenTextures(1,&m_DepthComponent);
	glBindTexture(GL_TEXTURE_2D,m_DepthComponent);
	glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT,
				 pm_FrameDimension->width,pm_FrameDimension->height,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,NULL);
	Texture::set_texture_parameter_nearest_unfiltered();
	glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,m_DepthComponent,0);
#endif
}
