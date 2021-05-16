#pragma once

#include <vk_types.h>
#include <vector>
#include <glm/glm.hpp>


struct MeshPushConstants {
	glm::vec4 data;
	glm::mat4 render_matrix;
};


struct VertexInputDescription {
	std::vector<VkVertexInputAttributeDescription> attributes;
	std::vector<VkVertexInputBindingDescription> bindings;

	VkPipelineVertexInputStateCreateFlags flags = 0;
};


struct Vertex {
	glm::vec3 position;
	glm::vec3 normal;
	glm::vec3 color;

	static VertexInputDescription get_vertex_description();
};


struct Mesh {
	std::vector<Vertex> _vertices;

	AllocatedBuffer _vertexBuffer;

	bool load_mesh_from_file(const char* file);


	void generate_square_mesh(glm::vec3 color = {1.f,1.f,1.f});
	void generate_square_mesh(float size, glm::vec3 color = { 1.f,1.f,1.f });
	void generate_square_mesh(float w, float h, glm::vec3 color = { 1.f,1.f,1.f });

	void generate_cube_mesh();
};
