
#include <AetherEditor/UI/Inspectors/Components/MeshComponentInspector.hpp>

#include <Aether/Scene/Components/MeshComponent.hpp>

#include <IconsFontAwesome6.h>
#include <imgui.h>

namespace Aether {

bool MeshComponentInspector::Supports(const Entity &entity) const {
  return entity.HasComponent<MeshComponent>();
}

void MeshComponentInspector::OnImGuiRender(Entity &entity) {

  if (!Supports(entity)) {
    return;
  }

  const auto &meshComponent = entity.GetComponent<MeshComponent>();

  ImGui::Spacing();

  if (!ImGui::CollapsingHeader(ICON_FA_CUBE "  Mesh",
                               ImGuiTreeNodeFlags_DefaultOpen)) {
    return;
  }

  ImGui::Indent(8.0f);

  if (meshComponent.mesh) {

    ImGui::Text("Vertices");
    ImGui::SameLine(120.0f);
    ImGui::Text("%u", meshComponent.mesh->GetVertexCount());

    ImGui::Text("Indices");
    ImGui::SameLine(120.0f);
    ImGui::Text("%u", meshComponent.mesh->GetIndexCount());

  } else {
    ImGui::TextDisabled("No mesh assigned.");
  }

  ImGui::Unindent(8.0f);

  ImGui::Spacing();
  ImGui::Separator();
}

} // namespace Aether
