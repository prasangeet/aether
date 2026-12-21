
#include <Aether/Platform/Window.hpp>
#include <Aether/Renderer/Vulkan/VulkanGraphicsPipeline.hpp>
#include <Aether/Renderer/Vulkan/VulkanPipelineLayout.hpp>
#include <Aether/Renderer/Vulkan/VulkanShader.hpp>
#include <Aether/Scene/Components/IDComponent.hpp>
#include <Aether/Scene/Components/MeshComponent.hpp>
#include <Aether/Scene/Components/TransformComponent.hpp>
#include <Aether/Scene/Entity.hpp>
#include <AetherEditor/Renderer/EditorRenderer.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/gtc/matrix_inverse.hpp>

#include <cstdint>
#include <imgui.h>
#include <imgui_impl_vulkan.h>

#include <algorithm>
#include <iostream>
#include <sys/types.h>
#include <vulkan/vulkan_core.h>

#include <glm/glm.hpp>

namespace {
struct alignas(16) CameraData {
  glm::mat4 viewProjection;
  glm::mat4 model;
};

struct alignas(16) GridCameraData {
  glm::mat4 inverseViewProjection;
  glm::mat4 viewProjection;
  glm::vec4 cameraPosition;
};
} // namespace

namespace Aether {

// ------------------------------------------------------------
// INITIALIZATION
// ------------------------------------------------------------

bool EditorRenderer::Initialize(Window &window) {
  std::cout << "[EditorRenderer] Initializing Vulkan...\n";

  // Step 1: Initialize the Vulkan core resources.
  if (!InitializeVulkan(window)) {
    std::cerr << "[EditorRenderer] Vulkan initialization failed.\n";
    return false;
  }

  VkDescriptorSetLayoutBinding cameraBinding{};

  cameraBinding.binding = 0;
  cameraBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
  cameraBinding.descriptorCount = 1;
  cameraBinding.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
  cameraBinding.pImmutableSamplers = nullptr;

  // Create a descriptor set layout
  if (!m_SceneDescriptorSetLayout.Create(m_Device.GetHandle(),
                                         {cameraBinding})) {
    std::cerr
        << "[EditorRenderer] Failed to create scene descriptor set layout.\n";
    return false;
  }

  // Create a descriptor pool for camera uniform buffers.
  // This pool can allocate up to 100 descriptor sets.
  if (!m_SceneDescriptorPool.Create(
          m_Device.GetHandle(),
          100,  // Maximum number of descriptor sets.
          100)) // Number of uniform buffer descriptors.
  {
    std::cerr << "[EditorRenderer] Failed to create scene descriptor pool.\n";
    return false;
  }

  // Create pipeline layout using the camera descriptor set layout.
  if (!m_ScenePipelineLayout.Create(m_Device.GetHandle(),
                                    {m_SceneDescriptorSetLayout.GetHandle()})) {
    std::cerr << "[EditorRenderer] Failed to create scene pipeline layout.\n";
    return false;
  }

  // Load the compiled vertex shader.
  if (!m_SceneVertexShader.Load(m_Device.GetHandle(),
                                "assets/shaders/cube.vert.spv")) {
    std::cerr << "[EditorRenderer] Failed to load scene vertex shader.\n";
    return false;
  }

  // Load the compiled fragment shader.
  if (!m_SceneFragmentShader.Load(m_Device.GetHandle(),
                                  "assets/shaders/cube.frag.spv")) {
    std::cerr << "[EditorRenderer] Failed to load scene fragment shader.\n";
    return false;
  }

  if (!m_ScenePipeline.Create(
          m_Device.GetHandle(), m_ScenePipelineLayout.GetHandle(),
          m_SceneVertexShader.GetHandle(), m_SceneFragmentShader.GetHandle(),
          VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_D32_SFLOAT)) {
    std::cerr << "[EditorRenderer] Failed to create scene graphics pipeline.\n";
    return false;
  }

  // --------------------------------------------------------
  // SCENE GRID
  // --------------------------------------------------------

  // The grid camera data is accessed by the fragment shader.
  VkDescriptorSetLayoutBinding gridCameraBinding{};

  gridCameraBinding.binding = 0;
  gridCameraBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
  gridCameraBinding.descriptorCount = 1;
  gridCameraBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
  gridCameraBinding.pImmutableSamplers = nullptr;

  if (!m_GridDescriptorSetLayout.Create(m_Device.GetHandle(),
                                        {gridCameraBinding})) {
    std::cerr
        << "[EditorRenderer] Failed to create grid descriptor set layout.\n";
    return false;
  }

  if (!m_GridDescriptorPool.Create(m_Device.GetHandle(), 1, 1)) {
    std::cerr << "[EditorRenderer] Failed to create grid descriptor pool.\n";
    return false;
  }

  if (!m_GridPipelineLayout.Create(m_Device.GetHandle(),
                                   {m_GridDescriptorSetLayout.GetHandle()})) {
    std::cerr << "[EditorRenderer] Failed to create grid pipeline layout.\n";
    return false;
  }

  if (!m_GridVertexShader.Load(m_Device.GetHandle(),
                               "assets/shaders/grid.vert.spv")) {
    std::cerr << "[EditorRenderer] Failed to load grid vertex shader.\n";
    return false;
  }

  if (!m_GridFragmentShader.Load(m_Device.GetHandle(),
                                 "assets/shaders/grid.frag.spv")) {
    std::cerr << "[EditorRenderer] Failed to load grid fragment shader.\n";
    return false;
  }

  VulkanGraphicsPipeline::Options gridOptions{};

  gridOptions.useVertexInput = false;
  gridOptions.depthTestEnable = true;
  gridOptions.depthWriteEnable = false;
  gridOptions.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
  gridOptions.blendEnable = true;

  if (!m_GridPipeline.Create(
          m_Device.GetHandle(), m_GridPipelineLayout.GetHandle(),
          m_GridVertexShader.GetHandle(), m_GridFragmentShader.GetHandle(),
          VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_D32_SFLOAT, gridOptions)) {
    std::cerr << "[EditorRenderer] Failed to create grid graphics pipeline.\n";
    return false;
  }

  // Create the uniform buffer containing the grid camera matrices.
  if (!m_GridUniformBuffer.Create(m_PhysicalDevice.GetHandle(),
                                  m_Device.GetHandle(), sizeof(GridCameraData),
                                  VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                                  VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                      VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)) {
    std::cerr << "[EditorRenderer] Failed to create grid uniform buffer.\n";
    return false;
  }

  // Allocate the grid descriptor set.
  if (!m_GridDescriptorPool.Allocate(m_GridDescriptorSetLayout.GetHandle(),
                                     m_GridDescriptorSet)) {
    std::cerr << "[EditorRenderer] Failed to allocate grid descriptor set.\n";
    return false;
  }

  // Describe the grid uniform buffer.
  VkDescriptorBufferInfo gridBufferInfo{};

  gridBufferInfo.buffer = m_GridUniformBuffer.GetHandle();
  gridBufferInfo.offset = 0;
  gridBufferInfo.range = sizeof(GridCameraData);

  // Connect the uniform buffer to binding 0.
  VkWriteDescriptorSet gridDescriptorWrite{};

  gridDescriptorWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
  gridDescriptorWrite.dstSet = m_GridDescriptorSet;
  gridDescriptorWrite.dstBinding = 0;
  gridDescriptorWrite.dstArrayElement = 0;
  gridDescriptorWrite.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
  gridDescriptorWrite.descriptorCount = 1;
  gridDescriptorWrite.pBufferInfo = &gridBufferInfo;

  vkUpdateDescriptorSets(m_Device.GetHandle(), 1, &gridDescriptorWrite, 0,
                         nullptr);

  // Step 2: Retrieve the drawable dimensions in physical pixels.
  int width = 0;
  int height = 0;

  if (!window.GetSizeInPixels(width, height) || width <= 0 || height <= 0) {
    std::cerr << "[EditorRenderer] Failed to retrieve window dimensions.\n";
    return false;
  }

  // Step 3: Create swapchain and presentation resources.
  if (!CreateSwapchainResources(static_cast<uint32_t>(width),
                                static_cast<uint32_t>(height))) {
    std::cerr << "[EditorRenderer] Failed to create swapchain resources.\n";
    return false;
  }

  // Step 4: Initialize the ImGui Vulkan backend.
  if (!InitializeImGuiVulkan()) {
    std::cerr << "[EditorRenderer] ImGui Vulkan initialization failed.\n";
    return false;
  }

  // Step 5: Create the offscreen Scene View render target.
  if (!CreateSceneRenderTarget(m_RequestedSceneExtent.width,
                               m_RequestedSceneExtent.height)) {
    std::cerr << "[EditorRenderer] Scene render target creation failed.\n";
    return false;
  }

  m_Initialized = true;

  std::cout << "[EditorRenderer] Initialization complete.\n";

  return true;
}

void EditorRenderer::Shutdown() {
  // Wait until the GPU has finished using renderer resources.
  if (m_Device.GetHandle() != VK_NULL_HANDLE) {
    m_Device.WaitIdle();
  }

  // Remove the scene texture descriptor while ImGui's Vulkan
  // backend is still initialized.
  DestroySceneRenderTarget();

  // --------------------------------------------------------
  // SCENE GRID CLEANUP
  // --------------------------------------------------------

  // Destroy the grid descriptor pool before its referenced buffer.
  m_GridDescriptorPool.Destroy();
  m_GridUniformBuffer.Destroy();

  // Destroy the pipeline before its layout and shaders.
  m_GridPipeline.Destroy();
  m_GridPipelineLayout.Destroy();

  m_GridVertexShader.Destroy();
  m_GridFragmentShader.Destroy();

  // Destroy the descriptor set layout after its pool.
  m_GridDescriptorSetLayout.Destroy();

  m_GridDescriptorSet = VK_NULL_HANDLE;

  // Destroy descriptor sets and their pool.
  m_SceneDescriptorPool.Destroy();
  m_DescriptorSetCache.clear();

  // Release per-entity GPU buffers.
  m_UniformBufferCache.clear();
  m_MeshCache.clear();

  // Destroy the graphics pipeline before its dependencies.
  m_ScenePipeline.Destroy();

  // Destroy the pipeline layout and shader modules.
  m_ScenePipelineLayout.Destroy();

  m_SceneVertexShader.Destroy();
  m_SceneFragmentShader.Destroy();

  // The descriptor set layout is no longer referenced.
  m_SceneDescriptorSetLayout.Destroy();

  // Shut down the Vulkan backend while the ImGui context
  // is still alive.
  if (m_Initialized) {
    ImGui_ImplVulkan_Shutdown();
  }

  m_Initialized = false;

  std::cout << "[EditorRenderer] Shutdown complete.\n";
}

// ------------------------------------------------------------
// VULKAN INITIALIZATION
// ------------------------------------------------------------

bool EditorRenderer::InitializeVulkan(Window &window) {

  // Create the Vulkan instance.
  if (!m_Instance.Initialize()) {
    std::cerr << "[EditorRenderer] Failed to create Vulkan instance.\n";
    return false;
  }

  // Create the presentation surface associated with the SDL window.
  if (!m_Surface.Initialize(window.GetNativeWindow(), m_Instance.GetHandle())) {

    std::cerr << "[EditorRenderer] Failed to create Vulkan surface.\n";
    return false;
  }

  // Select the physical GPU.
  if (!m_PhysicalDevice.Select(m_Instance.GetHandle())) {
    std::cerr << "[EditorRenderer] Failed to select physical device.\n";
    return false;
  }

  // Discover graphics and presentation queue families.
  if (!m_QueueFamilies.Find(m_PhysicalDevice.GetHandle(),
                            m_Surface.GetHandle())) {

    std::cerr << "[EditorRenderer] Failed to find queue families.\n";
    return false;
  }

  // Create the logical device.
  if (!m_Device.Initialize(m_PhysicalDevice.GetHandle(), m_QueueFamilies)) {

    std::cerr << "[EditorRenderer] Failed to create logical device.\n";
    return false;
  }

  return true;
}

// ------------------------------------------------------------
// SWAPCHAIN AND RENDERING RESOURCES
// ------------------------------------------------------------

bool EditorRenderer::CreateSwapchainResources(uint32_t width, uint32_t height) {

  // Query the capabilities supported by the GPU and surface.
  if (!m_Swapchain.QuerySupport(m_PhysicalDevice.GetHandle(),
                                m_Surface.GetHandle())) {

    std::cerr << "[EditorRenderer] Failed to query swapchain support.\n";
    return false;
  }

  // Create the swapchain.
  if (!m_Swapchain.Create(m_PhysicalDevice.GetHandle(), m_Device.GetHandle(),
                          m_Surface.GetHandle(), m_QueueFamilies, width,
                          height)) {

    std::cerr << "[EditorRenderer] Failed to create swapchain.\n";
    return false;
  }

  // Create one image view for each swapchain image.
  if (!m_ImageViews.Initialize(m_Device.GetHandle(), m_Swapchain.GetImages(),
                               m_Swapchain.GetImageFormat())) {

    std::cerr << "[EditorRenderer] Failed to create image views.\n";
    return false;
  }

  std::cout << "[EditorRenderer] Swapchain resources created.\n";

  // Create the command pool only if it does not already exist.
  // During swapchain recreation, the existing pool is reused.
  if (!m_CommandPool.IsComplete()) {

    if (!m_CommandPool.Initialize(
            m_Device.GetHandle(),
            m_QueueFamilies.GetGraphicsFamily().value())) {

      std::cerr << "[EditorRenderer] Failed to create command pool.\n";
      return false;
    }
  }

  // Allocate one command buffer per swapchain image.
  const uint32_t imageCount =
      static_cast<uint32_t>(m_Swapchain.GetImages().size());

  if (!m_CommandBuffers.Initialize(m_Device.GetHandle(),
                                   m_CommandPool.GetHandle(), imageCount)) {

    std::cerr << "[EditorRenderer] Failed to allocate command buffers.\n";
    return false;
  }

  // Create synchronization objects for frames in flight
  // and swapchain image presentation.
  if (!m_SyncObjects.Initialize(m_Device.GetHandle(), MAX_FRAMES_IN_FLIGHT,
                                imageCount)) {

    std::cerr << "[EditorRenderer] Failed to create synchronization objects.\n";
    return false;
  }

  // Initially, no swapchain image is associated with a fence.
  m_ImagesInFlight.assign(imageCount, VK_NULL_HANDLE);

  std::cout
      << "[EditorRenderer] Command and synchronization resources created.\n";

  return true;
}

// ------------------------------------------------------------
// FRAME PREPARATION
// ------------------------------------------------------------

bool EditorRenderer::BeginFrame(Window &window) {

  // Detect framebuffer resize events and schedule swapchain recreation.
  if (window.ConsumeFramebufferResized()) {
    m_SwapchainRecreationPending = true;

    std::cout << "[EditorRenderer] Swapchain recreation scheduled.\n";
  }

  // Recreate the swapchain before starting another frame.
  if (m_SwapchainRecreationPending) {
    if (!RecreateSwapchain(window)) {
      // This can happen when the window is minimized.
      // Skip rendering until a valid framebuffer size is available.
      return false;
    }
  }

  if (!m_Initialized) {
    return false;
  }

  // Resize the Scene View before ImGui uses its texture descriptor.
  if (!ResizeSceneRenderTarget()) {
    return false;
  }

  // Prepare the Vulkan backend before ImGui::NewFrame().
  ImGui_ImplVulkan_NewFrame();

  return true;
}

// ------------------------------------------------------------
// FRAME RENDERING
// ------------------------------------------------------------

void EditorRenderer::DrawFrame(ImDrawData *drawData) {
  if (!m_Initialized || drawData == nullptr) {
    return;
  }

  // Wait for the previous submission associated with this frame slot.
  if (!m_SyncObjects.WaitForFrame(m_CurrentFrame)) {
    return;
  }

  const VkDevice device = m_Device.GetHandle();

  const VkSemaphore imageAvailable =
      m_SyncObjects.GetImageAvailableSemaphore(m_CurrentFrame);

  uint32_t imageIndex = 0;

  // Acquire an image from the swapchain.
  VkResult result =
      vkAcquireNextImageKHR(device, m_Swapchain.GetHandle(), UINT64_MAX,
                            imageAvailable, VK_NULL_HANDLE, &imageIndex);

  if (result == VK_ERROR_OUT_OF_DATE_KHR) {
    m_SwapchainRecreationPending = true;
    return;
  }

  if (result == VK_SUBOPTIMAL_KHR) {
    m_SwapchainRecreationPending = true;
  } else if (result != VK_SUCCESS) {
    std::cerr << "[EditorRenderer] Failed to acquire swapchain image: "
              << result << '\n';
    return;
  }

  // Wait for the previous submission using this swapchain image.
  if (m_ImagesInFlight[imageIndex] != VK_NULL_HANDLE) {
    result = vkWaitForFences(device, 1, &m_ImagesInFlight[imageIndex], VK_TRUE,
                             UINT64_MAX);

    if (result != VK_SUCCESS) {
      std::cerr << "[EditorRenderer] Failed waiting for image fence.\n";
      return;
    }
  }

  // The scene render target is shared between frames.
  // Wait until its previous GPU usage has completed before reusing it.
  if (m_SceneImageInFlight != VK_NULL_HANDLE) {
    result =
        vkWaitForFences(device, 1, &m_SceneImageInFlight, VK_TRUE, UINT64_MAX);

    if (result != VK_SUCCESS) {
      std::cerr << "[EditorRenderer] Failed waiting for scene image fence.\n";
      return;
    }
  }

  // Upload any scene meshes that haven't been uploaded yet.
  UpdateMeshCache();

  const VkFence frameFence = m_SyncObjects.GetInFlightFence(m_CurrentFrame);

  m_ImagesInFlight[imageIndex] = frameFence;

  // Reset and begin recording the command buffer for this image.
  if (!m_CommandBuffers.Reset(imageIndex)) {
    return;
  }

  if (!m_CommandBuffers.BeginRecording(imageIndex)) {
    return;
  }

  const VkCommandBuffer commandBuffer =
      m_CommandBuffers.GetBuffers()[imageIndex];

  const VkImage swapchainImage = m_Swapchain.GetImages()[imageIndex];
  const VkImageView swapchainImageView = m_ImageViews.GetViews()[imageIndex];

  // ========================================================
  // SCENE RENDERING
  // ========================================================

  // Transition the scene color image into color attachment layout.
  // The first frame starts from UNDEFINED. Later frames start from
  // SHADER_READ_ONLY_OPTIMAL because ImGui sampled the previous result.
  const VkPipelineStageFlags colorSourceStage =
      m_SceneColorLayout == VK_IMAGE_LAYOUT_UNDEFINED
          ? VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT
          : VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;

  const VkAccessFlags colorSourceAccess =
      m_SceneColorLayout == VK_IMAGE_LAYOUT_UNDEFINED
          ? 0
          : VK_ACCESS_SHADER_READ_BIT;

  if (!m_CommandBuffers.TransitionImageLayout(
          imageIndex, m_SceneColorImage.GetImage(), m_SceneColorLayout,
          VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, colorSourceStage,
          VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, colorSourceAccess,
          VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_ASPECT_COLOR_BIT)) {
    std::cerr << "[EditorRenderer] Failed to transition scene color image.\n";
    return;
  }

  // Transition the depth image into depth attachment layout.
  // The depth image is reused, so subsequent frames synchronize
  // previous depth writes before clearing and writing it again.
  const VkPipelineStageFlags depthSourceStage =
      m_SceneDepthLayout == VK_IMAGE_LAYOUT_UNDEFINED
          ? VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT
          : VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;

  const VkAccessFlags depthSourceAccess =
      m_SceneDepthLayout == VK_IMAGE_LAYOUT_UNDEFINED
          ? 0
          : VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

  if (!m_CommandBuffers.TransitionImageLayout(
          imageIndex, m_SceneDepthImage.GetImage(), m_SceneDepthLayout,
          VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, depthSourceStage,
          VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT, depthSourceAccess,
          VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
              VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
          VK_IMAGE_ASPECT_DEPTH_BIT)) {
    std::cerr << "[EditorRenderer] Failed to transition scene depth image.\n";
    return;
  }

  // Describe the scene color attachment.
  VkRenderingAttachmentInfo sceneColorAttachment{};

  sceneColorAttachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;

  sceneColorAttachment.imageView = m_SceneColorImage.GetImageView();
  sceneColorAttachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

  sceneColorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
  sceneColorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;

  // Clear the scene to a dark blue-gray background.
  sceneColorAttachment.clearValue.color = {{0.12f, 0.14f, 0.18f, 1.0f}};

  // Describe the scene depth attachment.
  VkRenderingAttachmentInfo sceneDepthAttachment{};

  sceneDepthAttachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;

  sceneDepthAttachment.imageView = m_SceneDepthImage.GetImageView();
  sceneDepthAttachment.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;

  sceneDepthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
  sceneDepthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;

  sceneDepthAttachment.clearValue.depthStencil = {1.0f, 0};

  // Configure dynamic rendering for the offscreen scene.
  VkRenderingInfo sceneRenderingInfo{};

  sceneRenderingInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
  sceneRenderingInfo.renderArea.offset = {0, 0};
  sceneRenderingInfo.renderArea.extent = m_SceneExtent;
  sceneRenderingInfo.layerCount = 1;

  sceneRenderingInfo.colorAttachmentCount = 1;
  sceneRenderingInfo.pColorAttachments = &sceneColorAttachment;
  sceneRenderingInfo.pDepthAttachment = &sceneDepthAttachment;

  // Begin the scene rendering pass.
  vkCmdBeginRendering(commandBuffer, &sceneRenderingInfo);

  // Render all visible scene meshes.
  DrawSceneGeometry(commandBuffer);

  // Render the editor-only procedural grid over the scene.
  DrawSceneGrid(commandBuffer);

  vkCmdEndRendering(commandBuffer);

  // The scene color image must be shader-readable before ImGui samples it.
  if (!m_CommandBuffers.TransitionImageLayout(
          imageIndex, m_SceneColorImage.GetImage(),
          VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
          VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
          VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
          VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
          VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
          VK_IMAGE_ASPECT_COLOR_BIT)) {
    std::cerr
        << "[EditorRenderer] Failed to transition scene image for sampling.\n";
    return;
  }

  m_SceneColorLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
  m_SceneDepthLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;

  // ========================================================
  // EDITOR / IMGUI RENDERING
  // ========================================================

  // Transition the acquired swapchain image into color attachment layout.
  if (!m_CommandBuffers.TransitionImageLayout(
          imageIndex, swapchainImage, VK_IMAGE_LAYOUT_UNDEFINED,
          VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
          VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
          VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, 0,
          VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_ASPECT_COLOR_BIT)) {
    std::cerr << "[EditorRenderer] Failed to transition swapchain image.\n";
    return;
  }

  VkRenderingAttachmentInfo colorAttachment{};

  colorAttachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;

  colorAttachment.imageView = swapchainImageView;
  colorAttachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

  colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
  colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;

  colorAttachment.clearValue.color = {{0.08f, 0.08f, 0.09f, 1.0f}};

  VkRenderingInfo renderingInfo{};

  renderingInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
  renderingInfo.renderArea.offset = {0, 0};
  renderingInfo.renderArea.extent = m_Swapchain.GetExtent();
  renderingInfo.layerCount = 1;

  renderingInfo.colorAttachmentCount = 1;
  renderingInfo.pColorAttachments = &colorAttachment;

  // Render the editor UI, including the Scene View texture.
  vkCmdBeginRendering(commandBuffer, &renderingInfo);

  ImGui_ImplVulkan_RenderDrawData(drawData, commandBuffer);

  vkCmdEndRendering(commandBuffer);

  // Transition the swapchain image into presentation layout.
  if (!m_CommandBuffers.TransitionImageLayout(
          imageIndex, swapchainImage, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
          VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
          VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
          VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
          VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, 0, VK_IMAGE_ASPECT_COLOR_BIT)) {
    std::cerr
        << "[EditorRenderer] Failed to transition image for presentation.\n";
    return;
  }

  if (!m_CommandBuffers.EndRecording(imageIndex)) {
    return;
  }

  // Reset the frame fence immediately before submission.
  if (!m_SyncObjects.ResetFrameFence(m_CurrentFrame)) {
    return;
  }

  const VkPipelineStageFlags waitStage =
      VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;

  const VkSemaphore renderFinished =
      m_SyncObjects.GetRenderFinishedSemaphore(imageIndex);

  VkSubmitInfo submitInfo{};

  submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
  submitInfo.waitSemaphoreCount = 1;
  submitInfo.pWaitSemaphores = &imageAvailable;
  submitInfo.pWaitDstStageMask = &waitStage;

  submitInfo.commandBufferCount = 1;
  submitInfo.pCommandBuffers = &commandBuffer;

  submitInfo.signalSemaphoreCount = 1;
  submitInfo.pSignalSemaphores = &renderFinished;

  // Submit scene and editor rendering in the same command buffer.
  result =
      vkQueueSubmit(m_Device.GetGraphicsQueue(), 1, &submitInfo, frameFence);

  if (result != VK_SUCCESS) {
    std::cerr << "[EditorRenderer] Failed to submit graphics commands: "
              << result << '\n';
    return;
  }

  // Remember which submission last used the shared scene target.
  m_SceneImageInFlight = frameFence;

  // Present the completed editor frame.
  VkPresentInfoKHR presentInfo{};

  presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
  presentInfo.waitSemaphoreCount = 1;
  presentInfo.pWaitSemaphores = &renderFinished;
  presentInfo.swapchainCount = 1;

  const VkSwapchainKHR swapchain = m_Swapchain.GetHandle();

  presentInfo.pSwapchains = &swapchain;
  presentInfo.pImageIndices = &imageIndex;

  result = vkQueuePresentKHR(m_Device.GetPresentQueue(), &presentInfo);

  if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR) {
    m_SwapchainRecreationPending = true;
  } else if (result != VK_SUCCESS) {
    std::cerr << "[EditorRenderer] Failed to present swapchain image: "
              << result << '\n';
  }

  m_CurrentFrame = (m_CurrentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
}

void EditorRenderer::DestroySwapchainResources() {
  // Release resources that depend on the current swapchain.
  // The logical device and command pool remain alive.

  m_SyncObjects.Destroy();
  m_CommandBuffers.Destroy();
  m_ImageViews.Destroy();
  m_Swapchain.Destroy();

  m_ImagesInFlight.clear();

  std::cout << "[EditorRenderer] Swapchain resources destroyed.\n";
}

bool EditorRenderer::InitializeImGuiVulkan() {
  const uint32_t imageCount =
      static_cast<uint32_t>(m_Swapchain.GetImages().size());

  if (imageCount < 2) {
    std::cerr
        << "[EditorRenderer] ImGui requires at least two swapchain images.\n";
    return false;
  }

  const uint32_t minImageCount = std::min(
      imageCount, std::max(2u, m_Swapchain.GetCapabilities().minImageCount));

  const VkFormat swapchainFormat = m_Swapchain.GetImageFormat();

  ImGui_ImplVulkan_InitInfo initInfo{};

  initInfo.ApiVersion = VK_API_VERSION_1_3;
  initInfo.Instance = m_Instance.GetHandle();
  initInfo.PhysicalDevice = m_PhysicalDevice.GetHandle();
  initInfo.Device = m_Device.GetHandle();

  initInfo.QueueFamily = m_QueueFamilies.GetGraphicsFamily().value();

  initInfo.Queue = m_Device.GetGraphicsQueue();

  initInfo.DescriptorPoolSize = 1000;

  initInfo.MinImageCount = minImageCount;
  initInfo.ImageCount = imageCount;

  initInfo.UseDynamicRendering = true;

  initInfo.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;

  initInfo.PipelineInfoMain.PipelineRenderingCreateInfo.sType =
      VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;

  initInfo.PipelineInfoMain.PipelineRenderingCreateInfo.colorAttachmentCount =
      1;

  initInfo.PipelineInfoMain.PipelineRenderingCreateInfo
      .pColorAttachmentFormats = &swapchainFormat;

  if (!ImGui_ImplVulkan_Init(&initInfo)) {
    std::cerr
        << "[EditorRenderer] Failed to initialize ImGui Vulkan backend.\n";
    return false;
  }

  std::cout << "[EditorRenderer] ImGui Vulkan backend initialized.\n";

  return true;
}

bool EditorRenderer::RecreateSwapchain(Window &window) {

  int width = 0;
  int height = 0;

  // A minimized window has no drawable area.
  // Keep recreation pending until it becomes visible again.
  if (!window.GetSizeInPixels(width, height) || width <= 0 || height <= 0) {
    return false;
  }

  std::cout << "[EditorRenderer] Recreating swapchain...";

  // Make sure no previous frame is using resources
  // that we are about to destroy.
  if (!m_Device.WaitIdle()) {
    std::cerr << "[EditorRenderer] Failed waiting for device idle.\n";
    return false;
  }

  // The old synchronization objects will be destroyed during
  // swapchain recreation. Do not retain a fence from that generation.
  m_SceneImageInFlight = VK_NULL_HANDLE;

  DestroySceneRenderTarget();

  // Shut down ImGui's Vulkan backend before destroying
  // the swapchain resources it depends on.
  ImGui_ImplVulkan_Shutdown();

  m_Initialized = false;

  std::cout << "[Swapchain] ImGui context: " << ImGui::GetCurrentContext()
            << '\n';

  // Destroy resources belonging to the old swapchain.
  DestroySwapchainResources();

  // Refresh the surface capabilities and presentation modes.
  if (!m_Swapchain.QuerySupport(m_PhysicalDevice.GetHandle(),
                                m_Surface.GetHandle())) {
    std::cerr << "[EditorRenderer] Failed to refresh swapchain support.\n";
    return false;
  }

  // Create the replacement swapchain and dependent resources.
  if (!CreateSwapchainResources(static_cast<uint32_t>(width),
                                static_cast<uint32_t>(height))) {
    std::cerr << "[EditorRenderer] Failed to recreate swapchain resources.\n";
    return false;
  }

  std::cout << "[Swapchain] ImGui context after Vulkan reinit: "
            << ImGui::GetCurrentContext() << '\n';

  // Rebuild the ImGui Vulkan pipeline for the new swapchain.
  if (!InitializeImGuiVulkan()) {
    std::cerr << "[EditorRenderer] Failed to reinitialize ImGui Vulkan.\n";
    return false;
  }

  // Recreate the Scene View images and register the color image
  // with the newly initialized ImGui Vulkan backend.
  if (!CreateSceneRenderTarget(1280, 720)) {
    std::cerr << "[EditorRenderer] Failed to recreate scene render target.\n";
    return false;
  }

  // Vulkan backend shutdown destroys platform windows and clears
  // the SDL handles stored in ImGui's main viewport.
  // Restore them so SDL mouse events can find the main viewport.
  ImGuiViewport *mainViewport = ImGui::GetMainViewport();

  SDL_Window *sdlWindow = window.GetNativeWindow();
  const SDL_WindowID windowID = SDL_GetWindowID(sdlWindow);

  mainViewport->PlatformHandle = (void *)(intptr_t)windowID;
  mainViewport->PlatformHandleRaw = sdlWindow;

  std::cout << "[Swapchain] Restored ImGui SDL handles: "
            << mainViewport->PlatformHandle << '\n';

  m_CurrentFrame = 0;
  m_SwapchainRecreationPending = false;
  m_Initialized = true;

  std::cout << "[EditorRenderer] Swapchain recreation complete.\n";

  return true;
}

bool EditorRenderer::CreateSceneRenderTarget(uint32_t width, uint32_t height) {
  if (width == 0 || height == 0) {
    std::cerr << "[EditorRenderer] Invalid scene render target dimensions.\n";
    return false;
  }

  // Remove the old ImGui descriptor before replacing the image it references.
  if (m_SceneTexture != VK_NULL_HANDLE) {
    ImGui_ImplVulkan_RemoveTexture(m_SceneTexture);
    m_SceneTexture = VK_NULL_HANDLE;
  }

  // Release any previously allocated render target resources.
  m_SceneColorImage.Destroy();
  m_SceneDepthImage.Destroy();

  m_SceneExtent = {width, height};

  // Newly created images start in the undefined layout.
  m_SceneColorLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  m_SceneDepthLayout = VK_IMAGE_LAYOUT_UNDEFINED;

  // The device is idle before a resize, so no submission owns this image.
  m_SceneImageInFlight = VK_NULL_HANDLE;

  // Create the color attachment.
  // The scene renderer writes to this image, and ImGui samples it later.
  const bool colorImageCreated = m_SceneColorImage.Create(
      m_PhysicalDevice.GetHandle(), m_Device.GetHandle(), m_SceneExtent,
      VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_TILING_OPTIMAL,
      VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
      VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, VK_IMAGE_ASPECT_COLOR_BIT);

  if (!colorImageCreated) {
    std::cerr << "[EditorRenderer] Failed to create scene color image.\n";
    return false;
  }

  // Create the depth attachment for depth testing in 3D scenes.
  const bool depthImageCreated = m_SceneDepthImage.Create(
      m_PhysicalDevice.GetHandle(), m_Device.GetHandle(), m_SceneExtent,
      VK_FORMAT_D32_SFLOAT, VK_IMAGE_TILING_OPTIMAL,
      VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
      VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);

  if (!depthImageCreated) {
    std::cerr << "[EditorRenderer] Failed to create scene depth image.\n";
    m_SceneColorImage.Destroy();
    return false;
  }

  // Register the color image with ImGui so ScenePanel can display it.
  m_SceneTexture =
      ImGui_ImplVulkan_AddTexture(m_SceneColorImage.GetImageView(),
                                  VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

  if (m_SceneTexture == VK_NULL_HANDLE) {
    std::cerr
        << "[EditorRenderer] Failed to register scene texture with ImGui.\n";
    m_SceneDepthImage.Destroy();
    m_SceneColorImage.Destroy();
    return false;
  }

  std::cout << "[EditorRenderer] Scene render target created: " << width << "x"
            << height << '\n';

  return true;
}

void EditorRenderer::DestroySceneRenderTarget() {
  // Remove the ImGui descriptor before destroying its referenced image view.
  if (m_SceneTexture != VK_NULL_HANDLE) {
    ImGui_ImplVulkan_RemoveTexture(m_SceneTexture);
    m_SceneTexture = VK_NULL_HANDLE;
  }

  // Release the GPU images and their associated memory and image views.
  m_SceneColorImage.Destroy();
  m_SceneDepthImage.Destroy();

  m_SceneImageInFlight = VK_NULL_HANDLE;
  m_SceneColorLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  m_SceneDepthLayout = VK_IMAGE_LAYOUT_UNDEFINED;

  std::cout << "[EditorRenderer] Scene render target destroyed.\n";
}

void EditorRenderer::UpdateMeshCache() {
  if (m_Scene == nullptr || m_Camera == nullptr) {
    return;
  }

  // Update the camera aspect ratio to match the Scene View.
  if (m_SceneExtent.height > 0) {
    m_Camera->aspectRatio = static_cast<float>(m_SceneExtent.width) /
                            static_cast<float>(m_SceneExtent.height);
  }

  // Calculate the view-projection matrix once per frame.
  const glm::mat4 viewProjection =
      m_Camera->GetProjectionMatrix() * m_Camera->GetViewMatrix();

  // Update the grid camera uniform buffer.
  GridCameraData gridCameraData{};

  gridCameraData.viewProjection = viewProjection;
  gridCameraData.inverseViewProjection = glm::inverse(viewProjection);
  gridCameraData.cameraPosition = glm::vec4(m_Camera->position, 1.0f);

  if (!m_GridUniformBuffer.CopyData(&gridCameraData, sizeof(GridCameraData))) {
    std::cerr << "[EditorRenderer] Failed to update grid uniform buffer.\n";
  }

  // Visit every entity in the active scene.
  for (const Entity &entity : m_Scene->GetEntities()) {
    if (!entity.IsValid()) {
      continue;
    }

    if (!entity.HasComponent<IDComponent>() ||
        !entity.HasComponent<MeshComponent>() ||
        !entity.HasComponent<TransformComponent>()) {
      continue;
    }

    const uint64_t id = entity.GetComponent<IDComponent>().id;
    const auto &meshComponent = entity.GetComponent<MeshComponent>();

    if (!meshComponent.mesh || !meshComponent.mesh->IsValid()) {
      continue;
    }

    // --------------------------------------------------------
    // GPU MESH
    // --------------------------------------------------------

    if (!m_MeshCache.contains(id)) {
      auto [meshIt, inserted] = m_MeshCache.try_emplace(id);

      if (inserted &&
          !meshIt->second.Create(m_PhysicalDevice.GetHandle(),
                                 m_Device.GetHandle(), *meshComponent.mesh)) {
        std::cerr << "[EditorRenderer] Failed to upload mesh for entity " << id
                  << '\n';

        m_MeshCache.erase(meshIt);
        continue;
      }
    }

    // --------------------------------------------------------
    // UNIFORM BUFFER
    // --------------------------------------------------------

    auto [bufferIt, bufferInserted] = m_UniformBufferCache.try_emplace(id);

    if (bufferInserted) {
      if (!bufferIt->second.Create(m_PhysicalDevice.GetHandle(),
                                   m_Device.GetHandle(), sizeof(CameraData),
                                   VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                                   VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                       VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)) {
        std::cerr << "[EditorRenderer] Failed to create uniform buffer for "
                  << "entity " << id << '\n';

        m_UniformBufferCache.erase(bufferIt);
        continue;
      }
    }

    // --------------------------------------------------------
    // DESCRIPTOR SET
    // --------------------------------------------------------

    auto [descriptorIt, descriptorInserted] =
        m_DescriptorSetCache.try_emplace(id);

    if (descriptorInserted) {
      if (!m_SceneDescriptorPool.Allocate(
              m_SceneDescriptorSetLayout.GetHandle(), descriptorIt->second)) {
        std::cerr << "[EditorRenderer] Failed to allocate descriptor set "
                  << "for entity " << id << '\n';

        m_DescriptorSetCache.erase(descriptorIt);
        continue;
      }

      // Describe the uniform buffer associated with this entity.
      VkDescriptorBufferInfo bufferInfo{};

      bufferInfo.buffer = bufferIt->second.GetHandle();
      bufferInfo.offset = 0;
      bufferInfo.range = sizeof(CameraData);

      // Connect the uniform buffer to binding 0 of the descriptor set.
      VkWriteDescriptorSet descriptorWrite{};

      descriptorWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;

      descriptorWrite.dstSet = descriptorIt->second;
      descriptorWrite.dstBinding = 0;
      descriptorWrite.dstArrayElement = 0;
      descriptorWrite.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
      descriptorWrite.descriptorCount = 1;
      descriptorWrite.pBufferInfo = &bufferInfo;

      vkUpdateDescriptorSets(m_Device.GetHandle(), 1, &descriptorWrite, 0,
                             nullptr);
    }

    // --------------------------------------------------------
    // UPDATE CAMERA AND MODEL MATRICES
    // --------------------------------------------------------

    CameraData cameraData{};

    cameraData.viewProjection = viewProjection;

    // Calculate the entity's world transform, including all ancestors
    glm::mat4 worldMatrix{1.0f};

    if (!m_Scene->GetWorldTransformMatrix(entity, worldMatrix)) {
      std::cerr << "[EditorRenderer] Failed to calculate world transform "
                << "for entity " << id << ". Skipping model update.\n";
      continue;
    }

    cameraData.model = worldMatrix;

    if (!bufferIt->second.CopyData(&cameraData, sizeof(CameraData))) {
      std::cerr << "[EditorRenderer] Failed to update uniform buffer for "
                << "entity " << id << '\n';
    }
  }
}

void EditorRenderer::DrawSceneGeometry(VkCommandBuffer commandBuffer) {

  if (m_Scene == nullptr || m_Camera == nullptr) {
    return;
  }

  // Bind the graphics pipeline used by all primitive meshes.
  vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                    m_ScenePipeline.GetHandle());

  // Configure the viewport to cover the Scene View render target.
  VkViewport viewport{};

  viewport.x = 0.0f;
  viewport.y = 0.0f;
  viewport.width = static_cast<float>(m_SceneExtent.width);
  viewport.height = static_cast<float>(m_SceneExtent.height);
  viewport.minDepth = 0.0f;
  viewport.maxDepth = 1.0f;

  vkCmdSetViewport(commandBuffer, 0, 1, &viewport);

  // Restrict rendering to the Scene View dimensions.
  VkRect2D scissor{};

  scissor.offset = {0, 0};
  scissor.extent = m_SceneExtent;

  vkCmdSetScissor(commandBuffer, 0, 1, &scissor);

  // Visit all entities and issue indexed draw calls.
  for (const Entity &entity : m_Scene->GetEntities()) {
    if (!entity.IsValid() || !entity.HasComponent<IDComponent>() ||
        !entity.HasComponent<MeshComponent>() ||
        !entity.HasComponent<TransformComponent>()) {
      continue;
    }

    const uint64_t id = entity.GetComponent<IDComponent>().id;

    const auto meshIt = m_MeshCache.find(id);
    const auto descriptorIt = m_DescriptorSetCache.find(id);

    // Skip entities whose GPU resources are unavailable.
    if (meshIt == m_MeshCache.end() ||
        descriptorIt == m_DescriptorSetCache.end() ||
        !meshIt->second.IsValid()) {
      continue;
    }

    const VulkanMesh &mesh = meshIt->second;

    // Bind the vertex buffer.
    const VkBuffer vertexBuffer = mesh.GetVertexBuffer();
    const VkDeviceSize vertexOffset = 0;

    vkCmdBindVertexBuffers(commandBuffer, 0, 1, &vertexBuffer, &vertexOffset);

    // Bind the index buffer.
    vkCmdBindIndexBuffer(commandBuffer, mesh.GetIndexBuffer(), 0,
                         VK_INDEX_TYPE_UINT32);

    // Bind the descriptor set containing this entity's matrices.
    const VkDescriptorSet descriptorSet = descriptorIt->second;

    vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                            m_ScenePipelineLayout.GetHandle(), 0, 1,
                            &descriptorSet, 0, nullptr);

    // Draw the indexed mesh.
    vkCmdDrawIndexed(commandBuffer, mesh.GetIndexCount(), 1, 0, 0, 0);
  }
}

bool EditorRenderer::ResizeSceneRenderTarget() {
  // Do nothing if the requested size is already active.
  if (m_RequestedSceneExtent.width == m_SceneExtent.width &&
      m_RequestedSceneExtent.height == m_SceneExtent.height) {
    return true;
  }

  // Avoid recreating images while GPU is still using them.
  if (!m_Device.WaitIdle()) {
    std::cerr << "[EditorRenderer] Failed waiting for device idle before "
                 "viewport resize.\n";
    return false;
  }

  std::cout << "[EditorRenderer] Resizing Scene View: " << m_SceneExtent.width
            << "x" << m_SceneExtent.height << "->"
            << m_RequestedSceneExtent.width << "x"
            << m_RequestedSceneExtent.height << '\n';

  // Recreate the color and depth images at the requested dimensions.
  if (!CreateSceneRenderTarget(m_RequestedSceneExtent.width,
                               m_RequestedSceneExtent.height)) {
    std::cerr << "[EditorRenderer] Failed to resize Scene view. \n";
    return false;
  }

  return true;
}

void EditorRenderer::DrawSceneGrid(VkCommandBuffer commandBuffer) {
  if (m_Camera == nullptr) {
    std::cerr << "[EditorRenderer] Cannot draw scene grid: camera is null.\n";
    return;
  }

  if (m_GridDescriptorSet == VK_NULL_HANDLE) {
    std::cerr
        << "[EditorRenderer] Cannot draw scene grid: descriptor set is null.\n";
    return;
  }

  if (m_GridPipeline.GetHandle() == VK_NULL_HANDLE) {
    std::cerr << "[EditorRenderer] Cannot draw scene grid: pipeline is null.\n";
    return;
  }

  if (m_SceneExtent.width == 0 || m_SceneExtent.height == 0) {
    std::cerr
        << "[EditorRenderer] Cannot draw scene grid: invalid scene extent.\n";
    return;
  }

  // Bind the grid graphics pipeline.
  vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                    m_GridPipeline.GetHandle());

  // Configure the viewport
  VkViewport viewport{};

  viewport.x = 0.0f;
  viewport.y = 0.0f;
  viewport.width = static_cast<float>(m_SceneExtent.width);
  viewport.height = static_cast<float>(m_SceneExtent.height);
  viewport.minDepth = 0.0f;
  viewport.maxDepth = 1.0f;

  vkCmdSetViewport(commandBuffer, 0, 1, &viewport);

  // Configure the scissor.
  VkRect2D scissor{};

  scissor.offset = {0, 0};
  scissor.extent = m_SceneExtent;

  vkCmdSetScissor(commandBuffer, 0, 1, &scissor);

  // Bind the grid camera descriptor set.
  vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                          m_GridPipelineLayout.GetHandle(), 0, 1,
                          &m_GridDescriptorSet, 0, nullptr);

  // Draw the fullscreen triangle.
  vkCmdDraw(commandBuffer, 3, 1, 0, 0);
}

} // namespace Aether
