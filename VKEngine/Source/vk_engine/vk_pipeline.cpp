#include "vk_pipeline.h"
#include "vk_initializers.h"
#include <iostream>

VkPipeline PipelineBuilder::build_pipeline(VkDevice device, VkRenderPass pass)
{
	//make viewport state from our stored viewport
	//at the moment we don't support multiple viewports or siccors
	VkPipelineViewportStateCreateInfo viewportCreateInfo = {};
	viewportCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
	viewportCreateInfo.pNext = nullptr;

	viewportCreateInfo.viewportCount = 1;
	viewportCreateInfo.pViewports = &_viewport;
	viewportCreateInfo.scissorCount = 1;
	viewportCreateInfo.pScissors = &_scissor;

	//setup dummy color blending, we aren't using transparent objects yet
	VkPipelineColorBlendStateCreateInfo blendCreateInfo = {};
	blendCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
	blendCreateInfo.pNext = nullptr;

	blendCreateInfo.logicOpEnable = VK_FALSE;
	blendCreateInfo.logicOp = VK_LOGIC_OP_COPY;
	blendCreateInfo.attachmentCount = 1;
	blendCreateInfo.pAttachments = &_colorBlendAttachment;


	//build the pipeline
	//use all the info structs into this one
	VkGraphicsPipelineCreateInfo graphicsCreateInfo = {};
	graphicsCreateInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
	graphicsCreateInfo.pNext = nullptr;

	graphicsCreateInfo.stageCount = _shaderStages.size();
	graphicsCreateInfo.pStages = _shaderStages.data();
	graphicsCreateInfo.pVertexInputState = &_vertexInputInfo;
	graphicsCreateInfo.pInputAssemblyState = &_inputAssembly;
	graphicsCreateInfo.pViewportState = &viewportCreateInfo;
	graphicsCreateInfo.pRasterizationState = &_rasterizer;
	graphicsCreateInfo.pMultisampleState = &_multisample;
	graphicsCreateInfo.pColorBlendState = &blendCreateInfo;
	graphicsCreateInfo.layout = _pipelineLayout;
	graphicsCreateInfo.renderPass = pass;
	graphicsCreateInfo.subpass = 0;
	graphicsCreateInfo.basePipelineHandle = VK_NULL_HANDLE;
	graphicsCreateInfo.pDepthStencilState = &_depthStencil;

	//easy to error out so we don't use the VK_CHECK
	VkPipeline newPipeline;
	if (vkCreateGraphicsPipelines(
		device, VK_NULL_HANDLE, 1, &graphicsCreateInfo, nullptr, &newPipeline) != VK_SUCCESS){
		std::cout << "Failed to create pipeline" << std::endl;
		return VK_NULL_HANDLE;
	} else {
		return newPipeline;
	}
}