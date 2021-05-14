#include "vk_mesh.h"
#include "tiny_obj_loader.h"
#include <iostream>

VertexInputDescription Vertex::get_vertex_description()
{
	VertexInputDescription description;

	//we will have just 1 vertex buffer binding, with a per-vertex rate
	VkVertexInputBindingDescription mainBinding = {};
	mainBinding.binding = 0;
	mainBinding.stride = sizeof(Vertex);
	mainBinding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

	description.bindings.push_back(mainBinding);

	//position will be stored at location 0
	VkVertexInputAttributeDescription positionAttribute = {};
	positionAttribute.binding = 0;
	positionAttribute.location = 0;
	positionAttribute.format = VK_FORMAT_R32G32B32_SFLOAT;
	positionAttribute.offset = offsetof(Vertex, position);

	description.attributes.push_back(positionAttribute);

	//normal will be stored at location 1
	VkVertexInputAttributeDescription normalAttribute = {};
	normalAttribute.binding = 0;
	normalAttribute.location = 1;
	normalAttribute.format = VK_FORMAT_R32G32B32_SFLOAT;
	normalAttribute.offset = offsetof(Vertex, normal);

	description.attributes.push_back(normalAttribute);

	//color will be stored at location 2
	VkVertexInputAttributeDescription colorAttribute = {};
	colorAttribute.binding = 0;
	colorAttribute.location = 2;
	colorAttribute.format = VK_FORMAT_R32G32B32_SFLOAT;
	colorAttribute.offset = offsetof(Vertex, color);

	description.attributes.push_back(colorAttribute);

	return description;
}

bool Mesh::load_mesh_from_file(const char* file)
{
	//This will contain the vertex arrays of the file
	tinyobj::attrib_t attribs;
	//shapes contains the info for each shape
	std::vector<tinyobj::shape_t> shapes;
	//Materials contain the materials of each shape but it is unused
	std::vector<tinyobj::material_t> materials;

	std::string warn;
	std::string err;

	//This function loads the object
	tinyobj::LoadObj(&attribs, &shapes, &materials, &warn, &err, file, nullptr);

	if (!warn.empty()){
		std::cout << "OBJ Loader warning " << warn << std::endl;
	}

	if (!err.empty()){
		std::cerr << "OBJ loader error " << err << std::endl;
		return false;
	}

	
	//Example code from tutorial more can be found here https://github.com/tinyobjloader/tinyobjloader

	//loop over the shapes
	for (size_t s = 0; s < shapes.size(); s++) {
		size_t indexOffset = 0;
		//loop over the faces
		for (size_t f = 0; f < shapes[s].mesh.num_face_vertices.size(); f++) {
			
			//hardcoded for loading triangles
			//Won't work if the model hasn't been triangulated
			int fv = 3;

			//loop over the vertices
			for (size_t v = 0; v < fv; v++){
				tinyobj::index_t idx = shapes[s].mesh.indices[indexOffset + v];

				//vertex position
				tinyobj::real_t vx = attribs.vertices[3 * idx.vertex_index + 0];
				tinyobj::real_t vy = attribs.vertices[3 * idx.vertex_index + 1];
				tinyobj::real_t vz = attribs.vertices[3 * idx.vertex_index + 2];

				//vertex normal
				tinyobj::real_t nx = attribs.normals[3 * idx.normal_index + 0];
				tinyobj::real_t ny = attribs.normals[3 * idx.normal_index + 1];
				tinyobj::real_t nz = attribs.normals[3 * idx.normal_index + 2];

				Vertex newVertex;
				newVertex.position.x = vx;
				newVertex.position.y = vy;
				newVertex.position.z = vz;

				newVertex.normal.x = nx;
				newVertex.normal.y = ny;
				newVertex.normal.z = nz;

				newVertex.color = newVertex.normal;

				_vertices.push_back(newVertex);

			} //end for vertices loop

			indexOffset += fv;

		}//end for faces loop
	} //end for shapes loop

	return true;
}
