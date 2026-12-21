
#include <AetherEditor/UI/Inspectors/Components/TransformComponentInspector.hpp>

#include <Aether/Scene/Components/TransformComponent.hpp>

#include <IconsFontAwesome6.h>
#include <glm/trigonometric.hpp>
#include <imgui.h>

namespace Aether {

namespace {

// ------------------------------------------------------------
// AXIS CONTROL
// ------------------------------------------------------------

void DrawAxisControl(const char *axis, float &value, const ImVec4 &color,
                     float width) {

  ImGui::PushID(axis);

  ImGui::PushStyleColor(ImGuiCol_Button, color);
  ImGui::PushStyleColor(
      ImGuiCol_ButtonHovered,
      ImVec4(color.x * 1.2f, color.y * 1.2f, color.z * 1.2f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, color);

  if (ImGui::Button(axis, ImVec2(22.0f, 0.0f))) {
    value = 0.0f;
  }

  ImGui::PopStyleColor(3);

  ImGui::SameLine(0.0f, 3.0f);

  ImGui::SetNextItemWidth(width - 25.0f);

  ImGui::DragFloat("##Value", &value, 0.1f, 0.0f, 0.0f, "%.3f");

  ImGui::PopID();
}

// ------------------------------------------------------------
// VECTOR3 CONTROL
// ------------------------------------------------------------

void DrawVector3Control(const char *label, glm::vec3 &values, float dragSpeed,
                        const glm::vec3 &resetValue, const char *resetTooltip,
                        bool displayDegrees = false) {

  ImGui::PushID(label);

  // ----------------------------------------------------
  // PROPERTY LABEL
  // ----------------------------------------------------

  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted(label);

  // ----------------------------------------------------
  // RESET BUTTON
  // ----------------------------------------------------

  constexpr float resetButtonWidth = 28.0f;

  const float contentRight = ImGui::GetWindowContentRegionMax().x;

  ImGui::SameLine(contentRight - resetButtonWidth);

  if (ImGui::Button(ICON_FA_ROTATE_LEFT,
                    ImVec2(resetButtonWidth, ImGui::GetFrameHeight()))) {

    values = resetValue;
  }

  if (ImGui::IsItemHovered()) {
    ImGui::SetTooltip("%s", resetTooltip);
  }

  // ----------------------------------------------------
  // AXIS CONTROLS
  // ----------------------------------------------------

  const float totalWidth = ImGui::GetContentRegionAvail().x;
  const float spacing = ImGui::GetStyle().ItemSpacing.x;

  const float axisWidth = (totalWidth - spacing * 2.0f) / 3.0f;

  const ImVec4 xColor(0.75f, 0.22f, 0.22f, 1.0f);
  const ImVec4 yColor(0.25f, 0.65f, 0.30f, 1.0f);
  const ImVec4 zColor(0.25f, 0.45f, 0.80f, 1.0f);

  DrawAxisControl("X", values.x, xColor, axisWidth);

  ImGui::SameLine();

  DrawAxisControl("Y", values.y, yColor, axisWidth);

  ImGui::SameLine();

  DrawAxisControl("Z", values.z, zColor, axisWidth);

  ImGui::PopID();

  ImGui::Spacing();
}

} // namespace

// ------------------------------------------------------------
// TRANSFORM INSPECTOR
// ------------------------------------------------------------

bool TransformComponentInspector::Supports(const Entity &entity) const {
  return entity.HasComponent<TransformComponent>();
}

void TransformComponentInspector::OnImGuiRender(Entity &entity) {

  if (!Supports(entity)) {
    return;
  }

  auto &transform = entity.GetComponent<TransformComponent>().transform;

  ImGui::Spacing();

  // Component header.
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f, 6.0f));

  const bool expanded = ImGui::CollapsingHeader(
      ICON_FA_UP_DOWN_LEFT_RIGHT "  Transform", ImGuiTreeNodeFlags_DefaultOpen);

  ImGui::PopStyleVar();

  if (!expanded) {
    return;
  }

  ImGui::Indent(8.0f);

  // Position.
  DrawVector3Control("Position", transform.position, 0.1f, glm::vec3(0.0f),
                     "Reset Position");

  // Rotation.
  glm::vec3 rotationDegrees = glm::degrees(transform.rotation);

  rotationDegrees.x = glm::mod(rotationDegrees.x + 180.0f, 360.0f) - 180.0f;

  rotationDegrees.y = glm::mod(rotationDegrees.y + 180.0f, 360.0f) - 180.0f;

  rotationDegrees.z = glm::mod(rotationDegrees.z + 180.0f, 360.0f) - 180.0f;

  DrawVector3Control("Rotation", rotationDegrees, 1.0f, glm::vec3(0.0f),
                     "Reset Rotation");

  transform.rotation = glm::radians(rotationDegrees);

  // Scale.
  DrawVector3Control("Scale", transform.scale, 0.01f, glm::vec3(1.0f),
                     "Reset Scale");

  ImGui::Unindent(8.0f);

  ImGui::Spacing();
  ImGui::Separator();
}

} // namespace Aether
