#pragma once

#include <Aether/Scene/Entity.hpp>
#include <AetherEditor/UI/Inspectors/IComponentInspector.hpp>

#include <memory>
#include <utility>
#include <vector>

namespace Aether {

class ComponentInspectorRegistry {
public:
  // Registers a component specific inspector.
  template <typename TInspector, typename... TArgs>
  TInspector &Register(TArgs &&...args) {
    auto inspector = std::make_unique<TInspector>(std::forward<TArgs>(args)...);

    TInspector &reference = *inspector;

    m_Inspectors.emplace_back(std::move(inspector));

    return reference;
  }

  // Renders all inspectors that support the given entity.
  void OnImGuiRender(Entity &entity);

private:
  std::vector<std::unique_ptr<IComponentInspector>> m_Inspectors;
};

} // namespace Aether
