workspace "SleekThink"
    configurations { "Debug", "Release" }
    location "build"
    language "C++"
    cppdialect "C++17"
    staticruntime "on"

    targetdir "bin/%{cfg.buildcfg}"
    objdir "build/obj/%{prj.name}/%{cfg.buildcfg}"

    includedirs {
        "src",
        "src/sleek",
        "src/library",
        "src/app",
    }

    defines {
        "GL_GLEXT_LEGACY",
        "GLEW_STATICY",
        "GL3_PROTOTYPES",
        "GLX_GLXEXT_LEGACY",
        "GLM_FORCE_PRECISION_MEDIUMP_FLOAT",
        "GLM_FORCE_PRECISION_MEDIUMP_DOUBLE",
        "GLM_FORCE_PRECISION_MEDIUMP_INT",
        "GLM_FORCE_PRECISION_MEDIUMP_UINT",
        "SOURCE_PATH_SIZE=" .. string.len(os.getcwd() .. "/"),
    }

    filter "system:linux"
        links { "pthread", "stdc++fs", "zip" }
        buildoptions { "-fopenmp" }
        linkoptions { "-fopenmp" }

    filter "system:windows"
        defines { "win_device_support" }

    filter "configurations:Debug"
        defines { "DEBUG" }
        symbols "On"
        optimize "Off"
        buildoptions { "-g2", "-pg", "-fno-inline-functions", "-fno-inline" }

    filter "configurations:Release"
        symbols "Off"
        optimize "On"
        buildoptions { "-ffast-math", "-Os" }

    filter {}

local function pkg_exists(name)
    return os.execute("pkg-config --exists " .. name .. " >/dev/null 2>&1")
end

local function use_pkg(name)
    if not pkg_exists(name) then
        return false
    end

    local cflags = os.outputof("pkg-config --cflags-only-I " .. name) or ""
    local libdirs_out = os.outputof("pkg-config --libs-only-L " .. name) or ""
    local libs = os.outputof("pkg-config --libs-only-l " .. name) or ""

    local inc = {}
    for dir in cflags:gmatch("-I(%S+)") do
        table.insert(inc, dir)
    end
    if #inc > 0 then
        includedirs(inc)
    end

    local dirs = {}
    for dir in libdirs_out:gmatch("-L(%S+)") do
        table.insert(dirs, dir)
    end
    if #dirs > 0 then
        libdirs(dirs)
    end

    local names = {}
    for lib in libs:gmatch("-l(%S+)") do
        table.insert(names, lib)
    end
    if #names > 0 then
        links(names)
    end

    return true
end

local function use_pkg_or_link(name, fallback)
    if not use_pkg(name) then
        links(fallback)
    end
end

filter "system:linux"
    use_pkg("freetype2")
    use_pkg("gl")
    use_pkg_or_link("glut", "glut")
    use_pkg_or_link("glew", "GLEW")

    if use_pkg("x11") then
        defines { "x11_device_support" }
        links { "Xxf86vm" }
    end
    if use_pkg("sdl") then
        defines { "sdl_device_support" }
    end
    if use_pkg("sdl2") then
        defines { "sdl2_device_support" }
    end
    if use_pkg("glfw3") then
        defines { "glfw3_device_support" }
    end
    if use_pkg("vulkan") then
        defines { "vk_context_support" }
        links { "shaderc" }
    end
    if use_pkg("libpng") then
        defines { "texture_loader_png_support" }
    end
    if use_pkg("libtiff-4") then
        defines { "texture_loader_tiff_support" }
    end
    if use_pkg("libjpeg") then
        defines { "texture_loader_jpeg_support" }
    end
filter {}

project "sleek-ext"
    kind "StaticLib"
    files {
        "src/library/**.c",
        "src/library/**.cpp",
        "src/library/**.h",
    }

project "sleek-engine"
    kind "StaticLib"
    files {
        "src/sleek/**.c",
        "src/sleek/**.cpp",
        "src/sleek/**.h",
    }

local examples = os.matchdirs("src/examples/*")
for _, dir in ipairs(examples) do
    local name = path.getname(dir)
    project("example_" .. name)
        kind "ConsoleApp"
        files {
            dir .. "/**.c",
            dir .. "/**.cpp",
            dir .. "/**.h",
        }
        includedirs { dir, "src/sleek" }
        links { "sleek-engine", "sleek-ext" }
end
