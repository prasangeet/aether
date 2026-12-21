
#include <Aether/Renderer/Mesh.hpp>
#include <Aether/Scene/Components/IDComponent.hpp>
#include <Aether/Scene/Components/MeshComponent.hpp>
#include <Aether/Scene/Components/TransformComponent.hpp>
#include <Aether/Scene/Scene.hpp>
#include <AetherEditor/UI/Panels/ScenePanel.hpp>
#include <glm/common.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/quaternion_geometric.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/vector_relational.hpp>
#include <imgui_internal.h>

#include <IconsFontAwesome6.h>
#include <ImGuizmo.h>
#include <imgui.h>

#include <cmath>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <limits>

namespace Aether {

namespace {

// Draws a compact icon-only transform tool.
//
// The active tool uses a restrained blue highlight, while
// inactive tools remain subtle. Tool names and shortcuts
// are shown on hover rather than permanently taking up space.
bool DrawToolButton(const char *icon, const char *tooltip, const char *shortcut,
                    bool active) {
  const ImVec4 activeColor(0.16f, 0.43f, 0.67f, 1.0f);
  const ImVec4 activeHovered(0.20f, 0.50f, 0.76f, 1.0f);
  const ImVec4 inactiveColor(0.0f, 0.0f, 0.0f, 0.0f);
  const ImVec4 inactiveHovered(0.25f, 0.28f, 0.32f, 1.0f);

  ImGui::PushStyleColor(ImGuiCol_Button, active ? activeColor : inactiveColor);
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
                        active ? activeHovered : inactiveHovered);
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, activeHovered);

  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));

  const bool pressed = ImGui::Button(icon, ImVec2(32.0f, 30.0f));

  if (ImGui::IsItemHovered()) {
    ImGui::BeginTooltip();
    ImGui::TextUnformatted(tooltip);
    ImGui::SameLine();
    ImGui::TextDisabled("(%s)", shortcut);
    ImGui::EndTooltip();
  }

  ImGui::PopStyleVar(2);
  ImGui::PopStyleColor(3);

  return pressed;
}

// Represents a ray in world space.
//
// A ray is defined by:
//   origin    - The point from which the ray starts.
//   direction - The normalized direction in which the ray travels.
//
// Keeping the direction normalized makes the intersection distance
// correspond to world-space distance.
struct Ray {
  glm::vec3 origin;
  glm::vec3 direction;
};

// Checks whether all three components of a vector are finite.
// Rejects NaN and positive/negative infinity.
bool IsFinite(const glm::vec3 &value) {
  return std::isfinite(value.x) && std::isfinite(value.y) &&
         std::isfinite(value.z);
}
// Checks whether both components of a 2D vector are finite.
bool IsFinite(const glm::vec2 &value) {
  return std::isfinite(value.x) && std::isfinite(value.y);
}

// Tests whether a ray intersects a triangle using the
// Möller–Trumbore intersection algorithm.
//
// The algorithm calculates the intersection using barycentric
// coordinates without explicitly calculating the triangle plane.
//
// Parameters:
//   ray         - Ray expressed in world space.
//   v0, v1, v2  - Three triangle vertices in world space.
//   outDistance - Receives the distance to the intersection.
//
// Returns:
//   true  - A valid intersection exists in front of the ray.
//   false - No intersection exists, or the input is invalid.
//
// This implementation is double-sided: triangles can be intersected
// from either their front or back face.
bool IntersectRayTriangle(const Ray &ray, const glm::vec3 &v0,
                          const glm::vec3 &v1, const glm::vec3 &v2,
                          float &outDistance) {

  // --------------------------------------------------------
  // INPUT VALIDATION
  // --------------------------------------------------------

  // Reject invalid or non-finite ray data.
  //
  // NaN and infinity values can otherwise propagate through
  // the intersection calculations and produce unreliable results.

  if (!IsFinite(ray.origin) || !IsFinite(ray.direction)) {
    std::cerr << "[ScenePanel] Ray intersection failed: non-finite ray data.\n";
    return false;
  }

  // Reject triangles containing invalid vertex coordinates.
  if (!IsFinite(v0) || !IsFinite(v1) || !IsFinite(v2)) {
    std::cerr << "[ScenePanel] Ray intersection failed: "
                 "non-finite triangle vertex.\n";
    return false;
  }
  // The algorithm assumes a normalized ray direction.
  // Reject zero-length or invalid direction vectors.
  constexpr float EPSILON = 0.000001f;

  const float directionLengthSquared = glm::dot(ray.direction, ray.direction);

  if (!isfinite(directionLengthSquared) ||
      directionLengthSquared < EPSILON * EPSILON) {
    std::cerr
        << "[ScenePanel] Ray intersection failed: invalid ray direction.\n";
    return false;
  }

  // DO not modify outDistance unless an intersection is found.
  // This prevents callers from accidentally using stale results.
  outDistance = std::numeric_limits<float>::max();

  // --------------------------------------------------------
  // TRIANGLE EDGE VECTORS
  // --------------------------------------------------------

  // Two edges originating from the first triangle vertex.
  //
  //       v2
  //       /\
  //      /  \
  //     /    \
  //    v0-----v1
  //
  // edge1 represents v0 -> v1.
  // edge2 represents v0 -> v2.
  const glm::vec3 edge1 = v1 - v0;
  const glm::vec3 edge2 = v2 - v0;

  // --------------------------------------------------------
  // DETERMINANT CALCULATION
  // --------------------------------------------------------

  // Calculate a vector perpendicular to the ray direction
  // and the second triangle edge.
  const glm::vec3 p = glm::cross(ray.direction, edge2);

  // The determinant indicates the relation between the ray direction
  // and the triangle's orientation.
  //
  // A determinant close to zero means:
  //    - The ray is nearly parallel to the triangle, or
  //    - The triangle is degenerate.
  //
  // Such cases cannot produce a numerically reliable intersection.
  const float determinant = glm::dot(edge1, p);

  if (!std::isfinite(determinant)) {
    std::cerr << "[ScenePanel] Ray intersection failed: invalid determinant.\n";
    return false;
  }

  if (glm::abs(determinant) < EPSILON) {
    return false;
  }

  const float inverseDeterminant = 1.0f / determinant;

  // --------------------------------------------------------
  // FIRST BARYCENTRIC COORDINATE (U)
  // --------------------------------------------------------

  // Vector from the first triangle vertex to the ray origin.
  const glm::vec3 t = ray.origin - v0;

  // Calculate the first barycentric coordinate.
  //
  // A valid point inside the triangle requires:
  // 0 <= u <= 1.
  const float u = glm::dot(t, p) * inverseDeterminant;

  if (!isfinite(u)) {
    std::cerr
        << "[ScenePanel] Ray intersection failed: invalid U coordinate.\n";
    return false;
  }

  if (u < 0.0f || u > 1.0f) {
    return false;
  }

  // --------------------------------------------------------
  // SECOND BARYCENTRIC COORDINATE (V)
  // --------------------------------------------------------

  // Calculate the vector perpendicular to the first triangle edge
  // and the vector from the triangle to the ray origin.
  const glm::vec3 q = glm::cross(t, edge1);

  // Calculate the second barycentric coordinate.
  const float v = glm::dot(ray.direction, q) * inverseDeterminant;

  if (!std::isfinite(v)) {
    std::cerr
        << "[ScenePanel] Ray intersection failed: invalid V coordinate.\n";
    return false;
  }

  // A point belongs to the triangle only when:
  //
  //   u >= 0
  //   v >= 0
  //   u + v <= 1
  //
  // The first two conditions have already been partially checked.
  if (v < 0.0f || u + v > 1.0f) {
    return false;
  }

  // --------------------------------------------------------
  // INTERSECTION DISTANCE
  // --------------------------------------------------------

  // Calculate the distance from the ray origin to the
  // intersection point along the ray direction.
  //
  // Since the ray direction is normalized, this is a
  // world-space distance.

  const float distance = glm::dot(edge2, q) * inverseDeterminant;

  if (!std::isfinite(distance)) {
    std::cerr << "[ScenePanel] Ray intersection failed: invalid distance.\n";
    return false;
  }

  // Reject intersections behind the ray origin and intersections
  // too close to the origin to be numerically reliable.
  if (distance <= EPSILON) {
    return false;
  }

  // --------------------------------------------------------
  // SUCCESS
  // --------------------------------------------------------

  outDistance = distance;
  return true;
}

// Converts a mouse position inside the Scene View viewport into a
// world-space ray.
//
// The mouse position and viewport bounds are expressed in screen pixels.
// The resulting ray originates on the camera's near clipping plane and
// points toward the far clipping plane.
bool CreateRayFromViewPort(const glm::vec2 &mousePosition,
                           const glm::vec2 &viewportPosition,
                           const glm::vec2 &viewportSize, const glm::mat4 &view,
                           const glm::mat4 &projection, Ray &outRay) {
  constexpr float EPSILON = 0.000001f;

  // --------------------------------------------------------
  // INPUT VALIDATION
  // --------------------------------------------------------

  if (!IsFinite(mousePosition) || !IsFinite(viewportPosition) ||
      !IsFinite(viewportSize) || viewportSize.x <= 0.0f ||
      viewportSize.y <= 0.0f) {

    std::cerr << "[ScenePanel] Cannot construct picking ray: "
                 "Invalid viewport or mouse coordinates.\n";
    return false;
  }

  // The mouse must be inside the rendered viewport.
  const glm::vec2 viewportEnd = viewportPosition + viewportSize;

  if (mousePosition.x < viewportPosition.x ||
      mousePosition.y < viewportPosition.y ||
      mousePosition.x >= viewportEnd.x || mousePosition.y >= viewportEnd.y) {
    return false;
  }

  // --------------------------------------------------------
  // SCREEN SPACE -> NORMALIZED DEVICE COORDINATES
  // --------------------------------------------------------

  const glm::vec2 mouseLocal = mousePosition - viewportPosition;

  const glm::vec2 uv = mouseLocal / viewportSize;

  // Convert [0, 1] coordinates into Vulkan NDC coordinates.
  //
  // X: left = -1, right = +1
  // Y: top = -1, bottom = +1
  //
  // The Y direction is consistent with Aether's Vulkan
  // projection matrix, which already applies the vertical flip.
  const glm::vec2 ndc = glm::vec2(uv.x * 2.0f - 1.0f, uv.y * 2.0f - 1.0f);

  // --------------------------------------------------------
  // INVERSE VIEW-PROJECTION MATRIX
  // --------------------------------------------------------

  const glm::mat4 viewProjection = projection * view;

  const float determinant = glm::determinant(viewProjection);

  if (!std::isfinite(determinant) || std::abs(determinant) <= EPSILON) {

    std::cerr << "[ScenePanel] Cannot construct picking ray: "
                 "View-projection matrix is singular.\n";
    return false;
  }

  const glm::mat4 inverseViewProjection = glm::inverse(viewProjection);

  // --------------------------------------------------------
  // UNPROJECT NEAR AND FAR CLIP-SPACE POINTS
  // --------------------------------------------------------

  // Vulkan uses a depth range of [0, 1].
  glm::vec4 nearPoint =
      inverseViewProjection * glm::vec4(ndc.x, ndc.y, 0.0f, 1.0f);

  glm::vec4 farPoint =
      inverseViewProjection * glm::vec4(ndc.x, ndc.y, 1.0f, 1.0f);

  // Validate the homogeneous coordinates before perspective division.
  auto IsFiniteVec4 = [](const glm::vec4 &value) {
    return std::isfinite(value.x) && std::isfinite(value.y) &&
           std::isfinite(value.z) && std::isfinite(value.w);
  };

  if (!IsFiniteVec4(nearPoint) || !IsFiniteVec4(farPoint) ||
      std::abs(nearPoint.w) <= EPSILON || std::abs(farPoint.w) <= EPSILON) {

    std::cerr << "[ScenePanel] Cannot construct picking ray: "
                 "Invalid unprojected coordinates.\n";
    return false;
  }

  // Convert from homogeneous coordinates into world coordinates.
  const glm::vec3 nearWorld = glm::vec3(nearPoint) / nearPoint.w;

  const glm::vec3 farWorld = glm::vec3(farPoint) / farPoint.w;

  if (!IsFinite(nearWorld) || !IsFinite(farWorld)) {
    std::cerr << "[ScenePanel] Cannot construct picking ray: "
                 "Non-finite world coordinates.\n";
    return false;
  }

  // --------------------------------------------------------
  // CONSTRUCT WORLD-SPACE RAY
  // --------------------------------------------------------

  const glm::vec3 direction = farWorld - nearWorld;
  const float directionLengthSquared = glm::dot(direction, direction);

  if (!std::isfinite(directionLengthSquared) ||
      directionLengthSquared <= EPSILON * EPSILON) {

    std::cerr << "[ScenePanel] Cannot construct picking ray: "
                 "Invalid ray direction.\n";
    return false;
  }

  outRay.origin = nearWorld;
  outRay.direction = glm::normalize(direction);

  return IsFinite(outRay.origin) && IsFinite(outRay.direction);
}

// Tests the picking ray against every mesh in the scene.
//
// Each mesh triangle is transformed from local space into world space
// before intersection testing. The closest valid intersection determines
// which entity is selected.
//
// Returns true when an entity is hit.
// Returns false when no entity intersects the ray.
bool RaycastScene(Scene &scene, const Ray &ray, Entity &outEntity) {

  float closestDistance = std::numeric_limits<float>::max();
  bool hitFound = false;

  // Examine every entity currently registered in the scene.
  for (Entity entity : scene.GetEntities()) {

    // Only entities containing both mesh and transform components
    // can participate in mesh-based picking.
    if (!entity.IsValid() || !entity.HasComponent<MeshComponent>() ||
        !entity.HasComponent<TransformComponent>()) {
      continue;
    }

    const auto &meshComponent = entity.GetComponent<MeshComponent>();

    // A missing or invalid mesh cannot be intersected.
    if (!meshComponent.mesh || !meshComponent.mesh->IsValid()) {
      continue;
    }

    const auto &vertices = meshComponent.mesh->GetVertices();

    const auto &indices = meshComponent.mesh->GetIndices();

    const auto &transform = entity.GetComponent<TransformComponent>().transform;

    // Calculate the complete world transform, including all parent transforms.
    glm::mat4 modelMatrix{1.0f};

    if (!scene.GetWorldTransformMatrix(entity, modelMatrix)) {
      std::cerr << "[ScenePanel] Failed to calculate world transform "
                << "for entity " << entity.GetComponent<IDComponent>().id
                << " during raycasting. Skipping entity.\n";
      continue;
    }

    // Process the mesh as a list of indexed triangles.
    // Every three indices describe one triangle.
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {

      const uint32_t index0 = indices[i];
      const uint32_t index1 = indices[i + 1];
      const uint32_t index2 = indices[i + 2];

      // Guard against malformed mesh index data.
      if (index0 >= vertices.size() || index1 >= vertices.size() ||
          index2 >= vertices.size()) {
        std::cerr
            << "[ScenePanel] Skipping triangle with invalid vertex indices.\n";
        continue;
      }

      // Retrieve the triangle's local-space vertices.
      const auto &vertex0 = vertices[index0];
      const auto &vertex1 = vertices[index1];
      const auto &vertex2 = vertices[index2];

      // Transform each vertex into world space.
      const glm::vec3 world0 = glm::vec3(
          modelMatrix * glm::vec4(vertex0.x, vertex0.y, vertex0.z, 1.0f));

      const glm::vec3 world1 = glm::vec3(
          modelMatrix * glm::vec4(vertex1.x, vertex1.y, vertex1.z, 1.0f));

      const glm::vec3 world2 = glm::vec3(
          modelMatrix * glm::vec4(vertex2.x, vertex2.y, vertex2.z, 1.0f));

      // Check whether the ray intersects this triangle.
      float intersectionDistance = 0.0f;

      if (IntersectRayTriangle(ray, world0, world1, world2,
                               intersectionDistance)) {

        // Keep only the closest intersection.
        // This ensures that objects in front are selected
        // instead of objects hidden behind them.
        if (intersectionDistance < closestDistance) {

          closestDistance = intersectionDistance;
          outEntity = entity;
          hitFound = true;
        }
      }
    }
  }

  return hitFound;
}

} // namespace

void ScenePanel::OnImGuiRender(EditorContext &context) {

  // Stores the currently selected transform operation.
  // W = Translate, E = Rotate, R = Scale.
  static int operation = 0;

  // Determines whether the transform gizmo operates in local
  // or world coordinate space.
  static bool localMode = false;

  // Camera navigation takes priority over scene interaction.
  // RMB is used for free-roam camera movement.
  const bool rightMouseDown = ImGui::IsMouseDown(ImGuiMouseButton_Right);

  const bool cameraNavigationActive = context.cameraFreeRoamActive;

  // Allow keyboard shortcuts only when the Scene View is focused
  // and neither camera navigation nor gizmo manipulation is active.
  if (context.sceneViewportFocused && !ImGuizmo::IsUsing() && !rightMouseDown &&
      !cameraNavigationActive) {

    if (ImGui::IsKeyPressed(ImGuiKey_W))
      operation = 0;

    if (ImGui::IsKeyPressed(ImGuiKey_E))
      operation = 1;

    if (ImGui::IsKeyPressed(ImGuiKey_R))
      operation = 2;
  }

  // Draw the transform toolbar.
  // Each button displays an icon, and its tooltip provides
  // the operation name and corresponding keyboard shortcut.

  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(5.0f, 3.0f));

  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(3.0f, 2.0f));

  if (DrawToolButton(ICON_FA_ARROWS_UP_DOWN_LEFT_RIGHT, "Move", "W",
                     operation == 0)) {
    operation = 0;
  }

  ImGui::SameLine(0.0f, 3.0f);

  if (DrawToolButton(ICON_FA_ROTATE, "Rotate", "E", operation == 1)) {
    operation = 1;
  }

  ImGui::SameLine(0.0f, 3.0f);

  if (DrawToolButton(ICON_FA_UP_RIGHT_AND_DOWN_LEFT_FROM_CENTER, "Scale", "R",
                     operation == 2)) {
    operation = 2;
  }

  // Separate the transform operations from the coordinate-space
  // selector to make the toolbar easier to read.
  ImGui::SameLine(0.0f, 9.0f);

  ImGui::PushStyleColor(ImGuiCol_Separator, ImVec4(0.35f, 0.37f, 0.40f, 0.65f));

  ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);

  ImGui::PopStyleColor();

  ImGui::SameLine(0.0f, 9.0f);

  // Let the user choose between world-space and local-space
  // transform operations.
  ImGui::SetNextItemWidth(92.0f);

  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);

  const char *modeLabel = localMode ? "Local" : "World";

  if (ImGui::BeginCombo("##CoordinateSpace", modeLabel,
                        ImGuiComboFlags_HeightSmall)) {

    if (ImGui::Selectable("World", !localMode))
      localMode = false;

    if (ImGui::Selectable("Local", localMode))
      localMode = true;

    ImGui::EndCombo();
  }

  ImGui::PopStyleVar();
  ImGui::PopStyleVar(2);

  // Visually separate the toolbar from the rendered scene.
  ImGui::Spacing();
  ImGui::Separator();

  // Retrieve the available content area for the scene texture.
  // This determines the rendered viewport dimensions.
  const ImVec2 availableSize = ImGui::GetContentRegionAvail();

  context.sceneViewportSize = glm::vec2(availableSize.x, availableSize.y);

  // Keep track of whether the Scene View window is focused.
  // This is used to control keyboard shortcuts.
  context.sceneViewportFocused = ImGui::IsWindowFocused();

  // Do not attempt to render or interact with an invalid viewport.
  if (availableSize.x <= 0.0f || availableSize.y <= 0.0f) {
    return;
  }

  // The scene texture is provided by the editor renderer.
  // Without it, there is nothing to display.
  if (context.sceneTexture == ImTextureID{}) {
    ImGui::TextDisabled("Scene render target unavailable.");
    return;
  }

  // Save the top-left screen-space position of the image.
  // This position is required to convert mouse coordinates
  // into coordinates relative to the rendered viewport.
  const ImVec2 imageMin = ImGui::GetCursorScreenPos();

  // Display the rendered scene inside the Scene View.
  ImGui::Image(ImTextureRef{context.sceneTexture}, availableSize);

  // Capture the image's interaction state immediately.
  // ImGui updates the last-item state whenever another widget
  // is submitted, so these values must be read here.
  context.sceneViewportHovered = ImGui::IsItemHovered();

  const bool viewportClicked = ImGui::IsItemClicked(ImGuiMouseButton_Left);

  const ImVec2 mouseScreenPosition = ImGui::GetMousePos();

  // Do not process scene interactions while the camera
  // controller has exclusive control of mouse input.
  if (rightMouseDown || cameraNavigationActive)
    return;

  // Prepare the gizmo matrices only when an entity with a
  // transform component is selected.
  //
  // Entity picking must remain independent of this condition:
  // the user must be able to select an entity when nothing
  // is currently selected.
  const bool hasValidSelection =
      context.selectedEntity.IsValid() &&
      context.selectedEntity.HasComponent<TransformComponent>();

  bool gizmoManipulated = false;

  if (hasValidSelection) {

    auto &transform =
        context.selectedEntity.GetComponent<TransformComponent>().transform;

    // Configure ImGuizmo to draw over the Scene View image.
    ImGuizmo::SetDrawlist();

    ImGuizmo::SetRect(imageMin.x, imageMin.y, availableSize.x, availableSize.y);

    // Retrieve the editor camera matrices.
    glm::mat4 view = context.editorCamera.GetViewMatrix();

    glm::mat4 projection = context.editorCamera.GetProjectionMatrix();

    // The camera projection contains Vulkan's vertical flip.
    // ImGuizmo expects the conventional orientation, so undo
    // that flip for gizmo calculations.
    projection[1][1] *= -1.0f;

    // Retrieve the selected entity's world transform.
    glm::mat4 model{1.0f};

    if (!context.scene->GetWorldTransformMatrix(context.selectedEntity,
                                                model)) {
      std::cerr << "[ScenePanel] Failed to calculate selected entity "
                << "world transform for gizmo.\n";
      return;
    }

    // Convert the toolbar operation into an ImGuizmo operation.
    const ImGuizmo::OPERATION gizmoOperation =
        operation == 0   ? ImGuizmo::TRANSLATE
        : operation == 1 ? ImGuizmo::ROTATE
                         : ImGuizmo::SCALE;

    // Select the coordinate system used by the gizmo.
    const ImGuizmo::MODE gizmoMode =
        localMode ? ImGuizmo::LOCAL : ImGuizmo::WORLD;

    // Manipulate the model matrix using the selected gizmo.
    // The function updates model when the user interacts with it.
    gizmoManipulated =
        ImGuizmo::Manipulate(glm::value_ptr(view), glm::value_ptr(projection),
                             gizmoOperation, gizmoMode, glm::value_ptr(model));

    // Apply the modified model matrix to the entity's transform.
    if (gizmoManipulated) {

      glm::mat4 localMatrix = model;

      const Entity parent = context.scene->GetParent(context.selectedEntity);

      if (parent.IsValid()) {

        glm::mat4 parentWorldMatrix{1.0f};

        if (!context.scene->GetWorldTransformMatrix(parent,
                                                    parentWorldMatrix)) {

          std::cerr << "[ScenePanel] Failed to calculate parent "
                    << "world transform.\n";
          return;
        }

        const float determinant = glm::determinant(parentWorldMatrix);

        if (!std::isfinite(determinant) || std::abs(determinant) < 0.000001f) {

          std::cerr << "[ScenePanel] Parent world matrix is singular. "
                    << "Cannot apply gizmo transformation.\n";
          return;
        }

        localMatrix = glm::inverse(parentWorldMatrix) * model;
      }

      if (!context.scene->SetLocalTransformFromMatrix(context.selectedEntity,
                                                      localMatrix)) {

        std::cerr << "[ScenePanel] Failed to apply gizmo transformation "
                  << "to selected entity.\n";
      }
    }
  }

  // Do not perform entity picking when the user clicks a gizmo.
  // ImGuizmo interaction takes priority over scene selection.
  const bool gizmoHovered = hasValidSelection && ImGuizmo::IsOver();

  const bool gizmoActive = hasValidSelection && ImGuizmo::IsUsing();

  // Construct a world-space ray only when the user clicks
  // the actual rendered Scene View image.
  //
  // Toolbar clicks and clicks outside the image must not
  // trigger entity picking.
  if (viewportClicked && context.sceneViewportHovered && !gizmoHovered &&
      !gizmoActive && !gizmoManipulated) {

    Ray pickingRay;

    const glm::vec2 mousePosition(mouseScreenPosition.x, mouseScreenPosition.y);

    const glm::vec2 viewportPosition(imageMin.x, imageMin.y);

    // Convert the mouse position into a world-space ray using
    // the editor camera's view and projection matrices.
    if (CreateRayFromViewPort(
            mousePosition, viewportPosition, context.sceneViewportSize,
            context.editorCamera.GetViewMatrix(),
            context.editorCamera.GetProjectionMatrix(), pickingRay)) {

      // Test the picking ray against all mesh entities in the scene.
      if (context.scene != nullptr) {

        Entity hitEntity;

        if (RaycastScene(*context.scene, pickingRay, hitEntity)) {

          // An entity was hit. Update the editor selection.
          context.selectedEntity = hitEntity;

        } else {

          // Clicking empty space clears the current selection.
          context.selectedEntity = Entity{};
        }

      } else {

        std::cerr << "[ScenePanel] Cannot perform entity picking: "
                     "No active scene is assigned to the editor context.\n";
      }
    }
  }
}

} // namespace Aether
