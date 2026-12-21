
#include <AetherEditor/UI/Panels/InspectorPanel.hpp>

#include <AetherEditor/UI/Inspectors/Components/MeshComponentInspector.hpp>
#include <AetherEditor/UI/Inspectors/Components/NameComponentInspector.hpp>
#include <AetherEditor/UI/Inspectors/Components/TransformComponentInspector.hpp>

#include <imgui.h>

namespace Aether {

InspectorPanel::InspectorPanel() {

  // Register component inspectors in display order.
  m_ComponentInspectors.Register<NameComponentInspector>();
  m_ComponentInspectors.Register<TransformComponentInspector>();
  m_ComponentInspectors.Register<MeshComponentInspector>();
}

void InspectorPanel::OnImGuiRender(EditorContext &context) {

  // Nothing to inspect when no entity is selected.
  if (!context.selectedEntity.IsValid()) {
    ImGui::TextDisabled("Select an object to inspect its components.");
    return;
  }

  Entity &entity = context.selectedEntity;

  // Delegate all component rendering to the registry.
  m_ComponentInspectors.OnImGuiRender(entity);
}

} // namespace Aether
