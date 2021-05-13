#pragma once

//TODO:
/*
Math utilities:
	Random Int

GetDeltaTime()

GetFrameRate()
*/

#include <string>

namespace Utils
{
	const std::string DATA_FOLDER_PATH = { "../VKEngine/Data/" };

	std::string GetDataFilePath(const char* folder_file);
}


#ifdef UTILITIES_IMPLEMENTATION

std::string Utils::GetDataFilePath(const char* folder_file)
{
	return (DATA_FOLDER_PATH + folder_file).c_str();
}

#endif
