
# Aether Engine Library

add_library(AetherEngine STATIC
    src/Core/Application.cpp
    src/Platform/Window.cpp
    src/Renderer/Vulkan/VulkanInstance.cpp
    src/Renderer/Vulkan/VulkanPhysicalDevice.cpp
    src/Renderer/Vulkan/VulkanQueueFamilies.cpp
    src/Renderer/Vulkan/VulkanSurface.cpp
    src/Renderer/Vulkan/VulkanDevice.cpp
    src/Renderer/Vulkan/VulkanSwapchain.cpp
    src/Renderer/Vulkan/VulkanImageViews.cpp
    src/Renderer/Vulkan/VulkanCommandPool.cpp
    src/Renderer/Vulkan/VulkanCommandBuffers.cpp
    src/Renderer/Vulkan/VulkanSyncObjects.cpp
    src/Renderer/Vulkan/VulkanShader.cpp
    src/Renderer/Vulkan/VulkanPipelineLayout.cpp
    src/Renderer/Vulkan/VulkanGraphicsPipeline.cpp
    src/Renderer/Vulkan/VulkanBuffer.cpp
    src/Renderer/Vulkan/VulkanDescriptorSetLayout.cpp
    src/Renderer/Vulkan/VulkanDescriptorPool.cpp
    src/Renderer/Vulkan/VulkanImage.cpp
    src/Renderer/Vulkan/VulkanMesh.cpp
    src/Renderer/PrimitiveGenerator.cpp
    src/Scene/CameraController.cpp
    src/Scene/Scene.cpp
    src/Scene/SceneHierarchy.cpp
    src/Core/Time.cpp
    src/Core/Input.cpp
)

target_include_directories(AetherEngine
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

find_package(Vulkan REQUIRED)
find_package(SDL3 CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)

target_link_libraries(AetherEngine
    PUBLIC
        Vulkan::Vulkan
        SDL3::SDL3
        glm::glm
        EnTT::EnTT
)

target_compile_features(AetherEngine PUBLIC cxx_std_20)

if(AETHER_ENABLE_VALIDATION)
  target_compile_definitions(AetherEngine
        PUBLIC
            AETHER_ENABLE_VALIDATION
    )
endif()

# Configure GLM to use Vulkan's clip-space depth convention.
#
# OpenGL: depth range [-1, 1]
# Vulkan: depth range [0, 1]
#
# PUBLIC ensures the same convention is used by every
# target consuming AetherEngine's public headers.
target_compile_definitions(AetherEngine
    PUBLIC
        GLM_FORCE_DEPTH_ZERO_TO_ONE
)
