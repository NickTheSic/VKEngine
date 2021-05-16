------------------------------------------------ Global
WorkingDirectory = "build"
outputdir = "%{cfg.buildcfg}-%{cfg.system}-%{cfg.architecture}"


------------------------------------------------ Solution
workspace "VKEngine"
    configurations  { "Debug", "Release" }
    location        (WorkingDirectory)
    startproject    "VKEngine"

    filter "system:windows"
        platforms       { "x64" }
        characterset    "MBCS"

        defines{
            "WIN32",
            "WIN64",
            "_WINDOWS",
        }


------------------------------------------------ Game Project
project "VKEngine"
    location    (WorkingDirectory)
    kind        "ConsoleApp"
    language    "C++"
    debugdir    "VKEngine"
    dependson {
        "vkbootstrap",
        "tinyobjloader",
    }

    includedirs {
        "VKEngine/Source",
        "VKEngine/Source/vk_engine",
        os.getenv("VULKAN_SDK") .. "/Include",
        os.getenv("VULKAN_SDK") .. "/Third-Party/Include",
        "ThirdParty/vk-bootstrap",
        "ThirdParty/vma",
        "ThirdParty/stb_image",
        "ThirdParty/tinyobjloader",
    }

    files {
        "VKEngine/Source/**.cpp",
        "VKEngine/Source/**.h",
    }

    targetdir (WorkingDirectory.."/bin/" ..outputdir.. "/%{prj.name}")
    objdir  (WorkingDirectory.."/bin-obj/")

    links {
        os.getenv("VULKAN_SDK") .. "/lib/vulkan-1",
        os.getenv("VULKAN_SDK") .. "/Third-Party/Bin/SDL2",
        os.getenv("VULKAN_SDK") .. "/Third-Party/Bin/SDL2main",
        (WorkingDirectory.."/bin/" ..outputdir.."/vkbootstrap"),
        (WorkingDirectory.."/bin/" ..outputdir.."/tinyobjloader"),
    }

    postbuildcommands{
        ("{COPY} " ..os.getenv("VULKAN_SDK").. "/Third-Party/Bin/SDL2.dll %{prj.location}bin/"..outputdir.."/%{prj.name}")
    }

    filter "system:windows"
        cppdialect "C++17"
        systemversion "latest"

   filter "configurations:Debug"
      defines { "DEBUG" }
      symbols "On"

    filter "configurations:Release"
      defines { "NDEBUG" }
      optimize "On"

    postbuildcommands{
        ("{COPY} %{prj.location}../VKEngine/Data %{prj.location}bin/"..outputdir.."/%{prj.name}/Data")
    }


---------------------------------------------------- Project Configuration files
project "PROJECT_CONFIG"
    location (WorkingDirectory)
    kind "none"

    files{
        "premake5.lua",
        "PremakeGenerateBuildFiles.bat",
        ".gitignore",
    }


------------------------------------------------------- Shaders project
project "Shaders"
    location (WorkingDirectory)
    kind "Utility"

    targetdir (WorkingDirectory.."/bin/" ..outputdir)
    objdir  (WorkingDirectory.."/bin-obj/")

    files{
        "VKEngine/Data/Shaders/**.vert",
        "VKEngine/Data/Shaders/**.frag",
        "VKEngine/Data/Shaders/**.bat",
        "VKEngine/Data/Shaders/**.spv",
    }


---------------------------------- A project to keep vk-bootstrap in the third party folder
project "vkbootstrap"
    location (WorkingDirectory)
    kind "StaticLib"
    language "C++"

    targetdir (WorkingDirectory.."/bin/" ..outputdir)
    objdir  (WorkingDirectory.."/bin-obj/")

    files{
        "ThirdParty/vk-bootstrap/**.*",
    }

    includedirs{
        os.getenv("VULKAN_SDK").. "/Include",
    }

    filter "configurations:Debug"
        defines { "DEBUG" }
        symbols "On"

    filter "configurations:Release"
        defines { "NDEBUG" }
        optimize "On"

---------------------------------------------- A Project for tinyobjloader to build a static lib
project "tinyobjloader"
    location (WorkingDirectory)
    kind "StaticLib"
    language "C"

    targetdir (WorkingDirectory.."/bin/"..outputdir)
    objdir (WorkingDirectory.."/bin-obj/")

    files{
        "ThirdParty/tinyobjloader/**.*"
    }

    filter "configurations:Debug"
        defines { "DEBUG" }
        symbols "On"

    filter "configurations:Release"
        defines { "NDEBUG" }
        optimize "On"
    
----------------------------------All files project
project "ALL_FILES"
    location (WorkingDirectory)
    kind "none"

    files{
        "**.*",
    }