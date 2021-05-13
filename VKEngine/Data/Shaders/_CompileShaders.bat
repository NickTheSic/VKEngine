
for %%f in (*.frag *.vert) do  %VULKAN_SDK%\Bin\glslc.exe -o %%f.spv %%f


pause
