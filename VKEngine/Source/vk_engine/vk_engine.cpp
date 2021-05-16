
#include "vk_engine.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_vulkan.h>

#include <vk_initializers.h>
#include <vk_pipeline.h>

#include "VkBootstrap.h"

#define VMA_IMPLEMENTATION
#include <vk_mem_alloc.h>

#include <glm/gtx/transform.hpp>

#include "Utilities.h"

#include <iostream>
#include <fstream>

#define VK_CHECK(x)															\
	do																		\
	{																		\
		VkResult err = x;													\
		if(err)																\
		{																	\
			std::cout << "Detected a Vulkan error: " << err << std::endl;	\
			abort();														\
		}																	\
	} while(0);		


void VulkanEngine::init()
{
	// We initialize SDL and create a window with it. 
	SDL_Init(SDL_INIT_VIDEO);

	SDL_WindowFlags window_flags = (SDL_WindowFlags)(SDL_WINDOW_VULKAN);
	
	_window = SDL_CreateWindow(
		"Vulkan Engine",
		SDL_WINDOWPOS_UNDEFINED,
		SDL_WINDOWPOS_UNDEFINED,
		_windowExtent.width,
		_windowExtent.height,
		window_flags
	);
	
	
	//Vulkan initialization
	init_vulkan();
	init_swapchain();
	init_commands();
	init_default_renderpass();
	init_framebuffers();
	init_sync_structures();

	init_pipelines();
	load_meshes();

	//everything went fine
	_isInitialized = true;
}

void VulkanEngine::cleanup()
{	
	if (_isInitialized) {

		vkWaitForFences(_Device, 1, &_renderFence, true, 1000000000);

		_mainDeletionQueue.flush();
		
		vkb::destroy_debug_utils_messenger(_Instance, _DebugMessenger);
		vkDestroySurfaceKHR(_Instance, _VulkanSurface, nullptr);
		vkDestroyDevice(_Device, nullptr);
		vkDestroyInstance(_Instance, nullptr);
		SDL_DestroyWindow(_window);
	}
}

void VulkanEngine::draw()
{
	//wait until the GPU renders the last frame.  1s timeout
	VK_CHECK(vkWaitForFences(_Device, 1, &_renderFence, true, 1000000000));
	VK_CHECK(vkResetFences(_Device, 1, &_renderFence));

	//request image from the swap chain
	uint32_t swapchainImageIndex;
	VK_CHECK(vkAcquireNextImageKHR(_Device, _Swapchain, 1000000000, _presentSemaphore, nullptr, &swapchainImageIndex));

	VK_CHECK(vkResetCommandBuffer(_mainCommandBuffer, 0));
	

	//naming it cmd for shorter writing
	VkCommandBuffer cmd = _mainCommandBuffer;

	VkCommandBufferBeginInfo cmdBeginInfo = {};
	cmdBeginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	cmdBeginInfo.pNext = nullptr;

	cmdBeginInfo.pInheritanceInfo = nullptr;
	cmdBeginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

	VK_CHECK(vkBeginCommandBuffer(cmd, &cmdBeginInfo));


	//make a clear color that will flash
	VkClearValue  clearValue;
	float flash = abs(sin(_frameNumber / 120.f));
	clearValue.color = { {0.f,0.f,flash, 1.f } };

	VkClearValue depthClear;
	depthClear.depthStencil.depth = 1.0f;

	//start the main render pass
	//we will use the clear color from above and the framebuffer index
	VkRenderPassBeginInfo rpInfo = vkinit::render_pass_begin_info(_renderPass, _windowExtent, _framebuffers[swapchainImageIndex]);

	//connect clear values
	rpInfo.clearValueCount = 2;
	VkClearValue clearValues[] = { clearValue, depthClear };
	rpInfo.pClearValues = &clearValues[0];


	//
	//DRAW CODE STARTS BELOW
	//

	vkCmdBeginRenderPass(cmd, &rpInfo, VK_SUBPASS_CONTENTS_INLINE);

	//Draw commands here
	
	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, _meshPipeline);
	
	VkDeviceSize offset = 0;
	vkCmdBindVertexBuffers(cmd, 0, 1, &_monkeyMesh._vertexBuffer._buffer, &offset);
	
	//make a model view matrix for rendering the object
	//camera position
	glm::vec3 camPos = { 0.f,0.f,-2.f };
	glm::mat4 view = glm::translate(glm::mat4(1.f), camPos);
	//camera projection
	glm::mat4 projection = glm::perspective(glm::radians(70.f), 
		(float)_windowExtent.width / (float)_windowExtent.height, 
		0.1f, 200.0f);

	projection[1][1] *= -1;
	//model rotation
	glm::mat4 model = glm::rotate(glm::mat4{ 1.0f }, glm::radians(_frameNumber * 0.4f), glm::vec3(0, 1, 0));

	//calculate final mesh matrix
	glm::mat4 mesh_matrix = projection * view * model;

	MeshPushConstants constants;
	constants.render_matrix = mesh_matrix;

	//upload the matrix to the GPU via pushconstants
	vkCmdPushConstants(cmd, _meshPipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(MeshPushConstants), &constants);

	//we can now draw
	vkCmdDraw(cmd, _monkeyMesh._vertices.size(), 1, 0, 0);


	vkCmdEndRenderPass(cmd);
	VK_CHECK(vkEndCommandBuffer(cmd));

	//
	//DRAW CODE ENDS ABOVE
	//


	//prepare the submission to the queue
	//we want to wait on the _presentSemaphore as that is signaled when the swapchain is ready
	//we signalm the _renderSemaphore to signal the rendering is finished
	VkSubmitInfo submitInfo = {};
	submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	submitInfo.pNext = nullptr;

	VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;

	submitInfo.pWaitDstStageMask = &waitStage;
	submitInfo.waitSemaphoreCount = 1;
	submitInfo.pWaitSemaphores = &_presentSemaphore;

	submitInfo.signalSemaphoreCount = 1;
	submitInfo.pSignalSemaphores = &_renderSemaphore;

	submitInfo.commandBufferCount = 1;
	submitInfo.pCommandBuffers = &cmd;

	VK_CHECK(vkQueueSubmit(_graphicsQueue, 1, &submitInfo, _renderFence));

	//this will put the image we just rendered on to the visible window
	//we want to wait for the _renderSemaphore
	//as it is needed to wait for the image to render before displaying it
	VkPresentInfoKHR presentInfo = {};
	presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
	presentInfo.pNext = nullptr;

	presentInfo.pSwapchains = &_Swapchain;
	presentInfo.swapchainCount = 1;

	presentInfo.pWaitSemaphores = &_renderSemaphore;
	presentInfo.waitSemaphoreCount = 1;

	presentInfo.pImageIndices = &swapchainImageIndex;
	VK_CHECK(vkQueuePresentKHR(_graphicsQueue, &presentInfo));

	_frameNumber++;
}

void VulkanEngine::run()
{
	SDL_Event e;
	bool bQuit = false;

	//main loop
	while (!bQuit)
	{
		//Handle events on queue
		while (SDL_PollEvent(&e) != 0)
		{
			////close the window when user alt-f4s or clicks the X button			
			if (e.type == SDL_QUIT) { 
				bQuit = true; 
			}

			else if (e.type == SDL_KEYDOWN) {
				switch (e.key.keysym.sym)
				{
				case SDLK_SPACE:
					_selectedShader++;

					if (_selectedShader > 1)
						_selectedShader = 0;

					break;
				case SDLK_ESCAPE:
					bQuit = true;
				default:
					//do nothing
					break;
				}//end switch e.key.keysym.sym
			} //end if e.type == SDL_KEYDOWN
		}

		draw();
	}
}


bool VulkanEngine::load_shader_module(const char* filePath, VkShaderModule* outShaderModule)
{
	std::ifstream file(filePath, std::ios::ate | std::ios::binary);

	if (!file.is_open()){
		return false; //File wasn't opened
	}

	//Read the file
	size_t fileSize = (size_t)file.tellg();

	std::vector<uint32_t> buffer(fileSize / sizeof(uint32_t));

	file.seekg(0);

	file.read(reinterpret_cast<char*>(buffer.data()), fileSize);

	file.close();
	//end reading file

	//crete shader module info
	VkShaderModuleCreateInfo shaderCreateInfo = {};
	shaderCreateInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
	shaderCreateInfo.pNext = nullptr;

	shaderCreateInfo.codeSize = buffer.size() * sizeof(uint32_t);
	shaderCreateInfo.pCode = buffer.data();

	VkShaderModule shaderModule;
	if (vkCreateShaderModule(_Device, &shaderCreateInfo, nullptr, &shaderModule) != VK_SUCCESS){
		return false;
	}

	*outShaderModule = shaderModule;
	return true;
}


void VulkanEngine::init_vulkan()
{
	vkb::InstanceBuilder builder;

	auto inst_ret = builder.set_app_name("MyVKEngine")
		.request_validation_layers(true)
		.require_api_version(1, 1, 0)
		.use_default_debug_messenger()
		.build();

	vkb::Instance vkb_inst = inst_ret.value();

	//store the instance
	_Instance = vkb_inst.instance;
	//store the debug messenger
	_DebugMessenger = vkb_inst.debug_messenger;

	//Get the surface of the window we opened with SDL
	SDL_Vulkan_CreateSurface(_window, _Instance, &_VulkanSurface);

	//use vkbootstrap to select a GPU
	//
	vkb::PhysicalDeviceSelector selector{ vkb_inst };
	vkb::PhysicalDevice physicalDevice = selector
		.set_minimum_version(1, 1)
		.set_surface(_VulkanSurface)
		.select()
		.value();

	vkb::DeviceBuilder deviceBuilder{ physicalDevice };

	vkb::Device vkbDevice = deviceBuilder.build().value();

	//get the device and use it for our vulkan application
	_Device = vkbDevice.device;
	_SelectedGPU = physicalDevice.physical_device;

	//use vkBootstrap to get graphics queue
	_graphicsQueue = vkbDevice.get_queue(vkb::QueueType::graphics).value();
	_graphicsQueueFamily = vkbDevice.get_queue_index(vkb::QueueType::graphics).value();

	//initialize the memory allocator
	VmaAllocatorCreateInfo allocateInfo = {};
	allocateInfo.physicalDevice = _SelectedGPU;
	allocateInfo.device = _Device;
	allocateInfo.instance = _Instance;
	vmaCreateAllocator(&allocateInfo, &_allocator);

	_mainDeletionQueue.push_function([=]() {
		vmaDestroyAllocator(_allocator);
	});
}

void VulkanEngine::init_swapchain()
{
	vkb::SwapchainBuilder swapchainBuilder{ _SelectedGPU, _Device, _VulkanSurface };

	vkb::Swapchain vkbSwapchain = swapchainBuilder
		.use_default_format_selection()
		//use vsync preset mode
		.set_desired_present_mode(VK_PRESENT_MODE_FIFO_KHR)
		.set_desired_extent(_windowExtent.width, _windowExtent.height)
		.build()
		.value();

	_Swapchain = vkbSwapchain.swapchain;
	_swapchainImages = vkbSwapchain.get_images().value();
	_swapchainImageViews = vkbSwapchain.get_image_views().value();

	_SwapchainImageFormat = vkbSwapchain.image_format;

	//create the depth buffer here
	VkExtent3D depthImageExtent = {
		_windowExtent.width,
		_windowExtent.height,
		1
	};
	
	//hardcoding the depth format to 32 bit float
	_depthFormat = VK_FORMAT_D32_SFLOAT;

	//the depth image will be an image with the format we selected and Depth Attachment usage flag
	VkImageCreateInfo dimg_info = vkinit::image_create_info(_depthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, depthImageExtent);

	//
	VmaAllocationCreateInfo dimg_allocinfo = {};
	dimg_allocinfo.usage = VMA_MEMORY_USAGE_GPU_ONLY;
	dimg_allocinfo.requiredFlags = VkMemoryPropertyFlags(VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

	vmaCreateImage(_allocator, &dimg_info, &dimg_allocinfo, &_depthImage._image, &_depthImage._allocation, nullptr);

	VkImageViewCreateInfo dimg_viewinfo = vkinit::image_view_create_info(_depthFormat, _depthImage._image, VK_IMAGE_ASPECT_DEPTH_BIT);

	VK_CHECK(vkCreateImageView(_Device, &dimg_viewinfo, nullptr, &_depthImageView));

	_mainDeletionQueue.push_function([=](){
		vkDestroyImageView(_Device, _depthImageView, nullptr);
		vmaDestroyImage(_allocator, _depthImage._image, _depthImage._allocation);
		vkDestroySwapchainKHR(_Device, _Swapchain, nullptr);
	});
}

void VulkanEngine::init_commands()
{
	//Create a command pool
	VkCommandPoolCreateInfo poolCreateInfo = vkinit::command_pool_create_info(_graphicsQueueFamily, 
		VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT);

	
	VK_CHECK(vkCreateCommandPool(_Device, &poolCreateInfo, nullptr, &_commandPool));


	//allocate the command buffer
	VkCommandBufferAllocateInfo allocateInfo = vkinit::command_buffer_allocate_info(_commandPool, 1);
	allocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
	allocateInfo.pNext = nullptr;

	allocateInfo.commandPool = _commandPool;
	allocateInfo.commandBufferCount = 1;
	allocateInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;

	VK_CHECK(vkAllocateCommandBuffers(_Device, &allocateInfo, &_mainCommandBuffer));

	_mainDeletionQueue.push_function([=]() {
		vkDestroyCommandPool(_Device, _commandPool, nullptr);
	});

}

void VulkanEngine::init_default_renderpass()
{
	//the render pass will use this attachment
	VkAttachmentDescription color_attachment = {};
	//the attachment will have the format needed by the swap chain
	color_attachment.format = _SwapchainImageFormat;
	//1 sample we won't be doing msaa
	color_attachment.samples = VK_SAMPLE_COUNT_1_BIT;
	//
	color_attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
	//we keep attachment stored when render pass ends
	color_attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
	//we don't care about stencil
	color_attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
	color_attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;

	//we don't know or care about the starting layout of the attachment
	color_attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	//after the renderpass ends, the image has to be ready
	color_attachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;


	VkAttachmentReference color_attachment_reference = {};
	//
	color_attachment_reference.attachment = 0;
	color_attachment_reference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

	//Depth attachment setup
	VkAttachmentDescription depth_attachment = {};
	depth_attachment.flags = 0;
	depth_attachment.format = _depthFormat;
	depth_attachment.samples = VK_SAMPLE_COUNT_1_BIT;
	depth_attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
	depth_attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
	depth_attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
	depth_attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
	depth_attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	depth_attachment.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

	VkAttachmentReference depth_ref = {};
	depth_ref.attachment = 1;
	depth_ref.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

	//create 1 subpass
	VkSubpassDescription subpass = {};
	subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
	subpass.colorAttachmentCount = 1;
	subpass.pColorAttachments = &color_attachment_reference;
	subpass.pDepthStencilAttachment = &depth_ref;


	VkAttachmentDescription attachments[2] = { color_attachment, depth_attachment };

	VkRenderPassCreateInfo renderpassinfo = {};
	renderpassinfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
	//connect the color attachment
	renderpassinfo.attachmentCount = 2;
	renderpassinfo.pAttachments = &attachments[0];
	//connect the subpass
	renderpassinfo.subpassCount = 1;
	renderpassinfo.pSubpasses = &subpass;

	VK_CHECK(vkCreateRenderPass(_Device, &renderpassinfo, nullptr, &_renderPass));

	_mainDeletionQueue.push_function([=]() {
		vkDestroyRenderPass(_Device, _renderPass, nullptr);
	});
}

void VulkanEngine::init_framebuffers()
{
	VkFramebufferCreateInfo fb_info = {};
	fb_info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
	fb_info.pNext = nullptr;

	fb_info.renderPass = _renderPass;
	fb_info.width = _windowExtent.width;
	fb_info.height = _windowExtent.height;
	fb_info.layers = 1;

	const uint32_t swapchain_imagecount = _swapchainImages.size();
	_framebuffers = std::vector<VkFramebuffer>(swapchain_imagecount);

	for (uint32_t i{ 0 }; i < swapchain_imagecount; i++)
	{
		VkImageView attachments[2];
		attachments[0] = _swapchainImageViews[i];
		attachments[1] = _depthImageView;

		fb_info.pAttachments = attachments;
		fb_info.attachmentCount = 2;
		VK_CHECK(vkCreateFramebuffer(_Device, &fb_info, nullptr, &_framebuffers[i]));

		_mainDeletionQueue.push_function([=]() {
			vkDestroyFramebuffer(_Device, _framebuffers[i], nullptr);
			vkDestroyImageView(_Device, _swapchainImageViews[i], nullptr);
		});
	}
}

void VulkanEngine::init_sync_structures()
{
	//Create fence
	VkFenceCreateInfo fenceInfo = {};
	fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
	fenceInfo.pNext = nullptr;
	fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

	VK_CHECK(vkCreateFence(_Device, &fenceInfo, nullptr, &_renderFence));

	_mainDeletionQueue.push_function([=]() {
		vkDestroyFence(_Device, _renderFence, nullptr);
	});

	//we don't need flags for the semaphore
	VkSemaphoreCreateInfo semaphoreInfo = {};
	semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
	semaphoreInfo.pNext = nullptr;
	semaphoreInfo.flags = 0;

	VK_CHECK(vkCreateSemaphore(_Device, &semaphoreInfo, nullptr, &_presentSemaphore));
	VK_CHECK(vkCreateSemaphore(_Device, &semaphoreInfo, nullptr, &_renderSemaphore));

	_mainDeletionQueue.push_function([=]() {
		vkDestroySemaphore(_Device, _renderSemaphore, nullptr);
		vkDestroySemaphore(_Device, _presentSemaphore, nullptr);
	});
}

void VulkanEngine::init_pipelines()
{
	//shader module creation
	VkShaderModule colorTriangleFragShader;
	if (!load_shader_module("../VKEngine/Data/Shaders/Coloured_Triangle.frag.spv", &colorTriangleFragShader)) {
		std::cout << "Falied to load frag shader for the color triangle " << std::endl;
	} else {
		std::cout << "Loaded the color triangle fragment shader" << std::endl;
	}

	//VkShaderModule colorTriangleVertShader;
	//if (!load_shader_module("../VKEngine/Data/Shaders/Coloured_Triangle.vert.spv", &colorTriangleVertShader)) {
	//	std::cout << "Falied to load vert shader for the color triangle " << std::endl;
	//}
	//else {
	//	std::cout << "Loaded the color triangle vertex shader" << std::endl;
	//}
	//
	//VkShaderModule redTriangleFragShader;
	//if (!load_shader_module("../VKEngine/Data/Shaders/RedTriangle.frag.spv", &redTriangleFragShader)) {
	//	std::cout << "Falied to load frag shader for the red triangle " << std::endl;
	//}
	//else {
	//	std::cout << "Loaded the red triangle fragment shader" << std::endl;
	//}
	//
	//VkShaderModule redTriangleVertShader;
	//if (!load_shader_module("../VKEngine/Data/Shaders/RedTriangle.vert.spv", &redTriangleVertShader)) {
	//	std::cout << "Falied to load vert shader for the red triangle " << std::endl;
	//}
	//else {
	//	std::cout << "Loaded the red triangle vertex shader" << std::endl;
	//}

	VkShaderModule meshVertShader;
	if (!load_shader_module(Utils::GetDataFilePath( "Shaders/tri_mesh.vert.spv").c_str(), &meshVertShader))
	{
		std::cout << "Error while loading the tri_mesh vert shader" << std::endl;
	}
	else {
		std::cout << "Successfully loaded the tri mesh vert shader" << std::endl;
	}


	//build the pipeline layout that controls the inputs/outputs of the shader
	//we are not using descriptor sets or other systems yet, so no need to use anything other than empty default
	//sVkPipelineLayoutCreateInfo pipeline_layout_info = vkinit::pipeline_layout_create_info();
	//sVK_CHECK(vkCreatePipelineLayout(_Device, &pipeline_layout_info, nullptr, &_trianglePipelineLayout));


	VkPipelineLayoutCreateInfo mesh_pipeline_layout_info = vkinit::pipeline_layout_create_info();

	//setup push constants
	VkPushConstantRange push_constant;
	//this push constant range starts at the beginning
	push_constant.offset = 0;
	//this push constant range takes up the size of a MeshPushConstants struct
	push_constant.size = sizeof(MeshPushConstants);
	//this push constant range is accessible only in the vertex shader
	push_constant.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;

	mesh_pipeline_layout_info.pPushConstantRanges = &push_constant;
	mesh_pipeline_layout_info.pushConstantRangeCount = 1;

	VK_CHECK(vkCreatePipelineLayout(_Device, &mesh_pipeline_layout_info, nullptr, &_meshPipelineLayout));


	PipelineBuilder pipelineBuilder;
	//pipelineBuilder._shaderStages.push_back(
	//	vkinit::pipeline_shader_stage_create_info(VK_SHADER_STAGE_VERTEX_BIT, colorTriangleVertShader));
	//pipelineBuilder._shaderStages.push_back(
	//	vkinit::pipeline_shader_stage_create_info(VK_SHADER_STAGE_FRAGMENT_BIT, colorTriangleFragShader));

	//vertex input controls how to read vertices, we aren't using it yet
	pipelineBuilder._vertexInputInfo = vkinit::vertex_input_state_create_info();

	//input assembly is the configuration for drawing triangle lists, strips, or individual points.
	//we are just going to draw triangle list
	pipelineBuilder._inputAssembly = vkinit::input_assembly_create_info(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST);

	//build viewport and scissor from swapchain extents
	pipelineBuilder._viewport.x = 0.f;
	pipelineBuilder._viewport.y = 0.f;
	pipelineBuilder._viewport.width = (float)_windowExtent.width;
	pipelineBuilder._viewport.height = (float)_windowExtent.height;
	pipelineBuilder._viewport.minDepth = 0.f;
	pipelineBuilder._viewport.maxDepth = 0.f;

	pipelineBuilder._scissor.offset = { 0,0 };
	pipelineBuilder._scissor.extent = _windowExtent;

	pipelineBuilder._rasterizer = vkinit::rasterization_state_create_info(VK_POLYGON_MODE_FILL);

	pipelineBuilder._multisample = vkinit::multisample_state_create_info();

	pipelineBuilder._colorBlendAttachment = vkinit::color_blend_attachment_state();

	//pipelineBuilder._pipelineLayout = _trianglePipelineLayout;

	//_colorTrianglePipeline = pipelineBuilder.build_pipeline(_Device, _renderPass);
	//
	////build the other pipeline
	//pipelineBuilder._shaderStages.clear();
	//
	//pipelineBuilder._shaderStages.push_back(
	//	vkinit::pipeline_shader_stage_create_info(VK_SHADER_STAGE_VERTEX_BIT, redTriangleVertShader));
	//pipelineBuilder._shaderStages.push_back(
	//	vkinit::pipeline_shader_stage_create_info(VK_SHADER_STAGE_FRAGMENT_BIT, redTriangleFragShader));
	//
	//_redTrianglePipeline = pipelineBuilder.build_pipeline(_Device, _renderPass);



	VertexInputDescription vertexDescription = Vertex::get_vertex_description();

	//connect to the pipeline
	pipelineBuilder._vertexInputInfo.pVertexBindingDescriptions = vertexDescription.bindings.data();
	pipelineBuilder._vertexInputInfo.vertexBindingDescriptionCount = vertexDescription.bindings.size();

	pipelineBuilder._vertexInputInfo.pVertexAttributeDescriptions = vertexDescription.attributes.data();
	pipelineBuilder._vertexInputInfo.vertexAttributeDescriptionCount = vertexDescription.attributes.size();

	pipelineBuilder._shaderStages.clear();

	pipelineBuilder._shaderStages.push_back(
		vkinit::pipeline_shader_stage_create_info(VK_SHADER_STAGE_VERTEX_BIT, meshVertShader));

	pipelineBuilder._shaderStages.push_back(
		vkinit::pipeline_shader_stage_create_info(VK_SHADER_STAGE_FRAGMENT_BIT, colorTriangleFragShader));

	pipelineBuilder._pipelineLayout = _meshPipelineLayout;

	pipelineBuilder._depthStencil = vkinit::depth_stencil_create_info(true, true, VK_COMPARE_OP_LESS_OR_EQUAL);

	_meshPipeline = pipelineBuilder.build_pipeline(_Device, _renderPass);


	//We can destroy shader modules and still use the pipeline
	vkDestroyShaderModule(_Device, meshVertShader, nullptr);
	//vkDestroyShaderModule(_Device, redTriangleFragShader, nullptr);
	//vkDestroyShaderModule(_Device, redTriangleVertShader, nullptr);
	vkDestroyShaderModule(_Device, colorTriangleFragShader, nullptr);
	//vkDestroyShaderModule(_Device, colorTriangleVertShader, nullptr);

	_mainDeletionQueue.push_function([=]() {
		//Destroy the pipelines
		vkDestroyPipeline(_Device, _meshPipeline, nullptr);
		//vkDestroyPipeline(_Device, _colorTrianglePipeline, nullptr);
		//vkDestroyPipeline(_Device, _redTrianglePipeline, nullptr);

		//destroy the pipeline layout
		//vkDestroyPipelineLayout(_Device, _trianglePipelineLayout, nullptr);
		vkDestroyPipelineLayout(_Device, _meshPipelineLayout, nullptr);
	});
}

void VulkanEngine::load_meshes()
{
	//make the array 3 vertices long
	_triangleMesh._vertices.resize(6);

	//vertex positions
	_triangleMesh._vertices[0].position = {  1.f, 1.f, 0.f };
	_triangleMesh._vertices[1].position = { -1.f, 1.f, 0.f };
	_triangleMesh._vertices[2].position = {  0.f,-1.f, 0.f };
	_triangleMesh._vertices[3].position = {  0.f, 1.f, 1.f };
	_triangleMesh._vertices[4].position = {  0.f,-1.f, 1.f };
	_triangleMesh._vertices[5].position = {  0.f, 0.f,-1.f };

	//vertex colors, all green
	_triangleMesh._vertices[0].color = { 0.9f, 1.f, 0.0f }; 
	_triangleMesh._vertices[1].color = { 0.3f, 1.f, 0.0f };
	_triangleMesh._vertices[2].color = { 0.f, 1.f, 0.0f }; 
	_triangleMesh._vertices[3].color = { 1.f, 0.0f, 0.3f };
	_triangleMesh._vertices[4].color = { 0.f, 1.f, 0.0f }; 
	_triangleMesh._vertices[5].color = { 0.3f, 1.f, 0.0f };

	//we don't care about the vertex normals

	_monkeyMesh.load_mesh_from_file(Utils::GetDataFilePath("Example/monkey_smooth.obj").c_str());
	//_monkeyMesh.generate_cube_mesh();
	//_monkeyMesh.generate_square_mesh(2.0f, 0.2f);

	upload_mesh(_triangleMesh);
	upload_mesh(_monkeyMesh);
}

void VulkanEngine::upload_mesh(Mesh& mesh)
{
	VkBufferCreateInfo bufferInfo = {};
	bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	bufferInfo.pNext = nullptr;

	bufferInfo.size = mesh._vertices.size() * sizeof(Vertex);
	bufferInfo.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;

	//let the VMA library know that this data should be writeable by CPU, but also readable by GPU
	VmaAllocationCreateInfo vmaallocInfo = {};
	vmaallocInfo.usage = VMA_MEMORY_USAGE_CPU_TO_GPU;

	VK_CHECK(vmaCreateBuffer(_allocator, &bufferInfo, &vmaallocInfo,
		&mesh._vertexBuffer._buffer,
		&mesh._vertexBuffer._allocation,
		nullptr));

	//add the destruction of triangle mesh buffer to the deletion queue
	_mainDeletionQueue.push_function([=]() {
		vmaDestroyBuffer(_allocator, mesh._vertexBuffer._buffer, mesh._vertexBuffer._allocation);
	});


	//copy the vertex data
	void* data;
	vmaMapMemory(_allocator, mesh._vertexBuffer._allocation, &data);
	memcpy(data, mesh._vertices.data(), mesh._vertices.size() * sizeof(Vertex));
	vmaUnmapMemory(_allocator, mesh._vertexBuffer._allocation);
}