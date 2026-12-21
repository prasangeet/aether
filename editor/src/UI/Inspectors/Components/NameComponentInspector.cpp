
#include <AetherEditor/UI/Inspectors/Components/NameComponentInspector.hpp>

#include <Aether/Scene/Components/NameComponent.hpp>

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

namespace Aether {

bool NameComponentInspector::Supports(const Entity &entity) const {
  return entity.HasComponent<NameComponent>();
}

void NameComponentInspector::OnImGuiRender(Entity &entity) {

  if (!Supports(entity)) {
    return;
  }

  auto &name = entity.GetComponent<NameComponent>();

  ImGui::SetNextItemWidth(-1.0f);

  ImGui::InputText("##EntityName", &name.name);
}

} // namespace Aether
