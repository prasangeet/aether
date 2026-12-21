
#pragma once

#include <AetherEditor/UI/Inspectors/ComponentInspectorRegistry.hpp>
#include <AetherEditor/UI/Panels/EditorPanel.hpp>

#include <string_view>

namespace Aether {

class InspectorPanel final : public EditorPanel {
public:
  InspectorPanel();

  std::string_view GetID() const override { return "aether.inspector"; }

  std::string_view GetTitle() const override { return "Inspector"; }

  void OnImGuiRender(EditorContext &context) override;

private:
  ComponentInspectorRegistry m_ComponentInspectors;
};

} // namespace Aether
