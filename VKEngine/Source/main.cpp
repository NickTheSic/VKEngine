#include <vk_engine.h>

#define UTILITIES_IMPLEMENTATION
#include "Utilities.h"

int main(int argc, char* argv[])
{
	VulkanEngine engine;

	engine.init();

	engine.run();

	engine.cleanup();

	return 0;
}