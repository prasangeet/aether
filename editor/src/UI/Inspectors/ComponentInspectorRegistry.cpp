
#include <AetherEditor/UI/Inspectors/ComponentInspectorRegistry.hpp>

namespace Aether {

void ComponentInspectorRegistry::OnImGuiRender(Entity &entity) {

  if (!entity.IsValid()) {
    return;
  }

  for (const auto &inspector : m_Inspectors) {

    if (!inspector) {
      continue;
    }

    if (inspector->Supports(entity)) {
      inspector->OnImGuiRender(entity);
    }
  }
}

} // namespace Aether
