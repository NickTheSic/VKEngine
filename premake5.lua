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
            "_WINDOWS",
        }


------------------------------------------------ Game Project
project "VKEngine"
    location    (WorkingDirectory)
    kind        "ConsoleApp"
    language    "C++"
    debugdir    "VKEngine"
    dependson {
        "vkbootstrap"
    }

    includedirs {
        "VKEngine/Source",
        "VKEngine/Source/vk_engine",
        os.getenv("VULKAN_SDK") .. "/Include",
        os.getenv("VULKAN_SDK") .. "/Third-Party/Include",
        "ThirdParty/vk-bootstrap",
        "ThirdParty/vma",
        "ThirdParty/stb_image",
    }

    files {
        "VKEngine/Source/**.cpp",
        "VKEngine/Source/**.h",
    }

    targetdir (WorkingDirectory.."/bin/" ..outputdir.. "/%{prj.name}")
    objdir  (WorkingDirectory.."/bin-obj/" ..outputdir)

    links {
        os.getenv("VULKAN_SDK") .. "/lib/vulkan-1",
        os.getenv("VULKAN_SDK") .. "/Third-Party/Bin/SDL2",
        os.getenv("VULKAN_SDK") .. "/Third-Party/Bin/SDL2main",
        (WorkingDirectory.."/bin/" ..outputdir.."/vkbootstrap"),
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
    objdir  (WorkingDirectory.."/bin-obj/" ..outputdir)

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
    
----------------------------------All files project
project "ALL_FILES"
    location (WorkingDirectory)
    kind "none"

    files{
        "**.*",
    }