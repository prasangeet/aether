#pragma once

#include <Aether/Scene/Entity.hpp>

namespace Aether {

// Base interface for all the component-specific inspector UIs
//
// Each implementation is responsible for detemining whether
// it can implement a component and rendering that component's UI.
class IComponentInspector {
public:
  virtual ~IComponentInspector() = default;

  // Returns true when the entity contains the component
  // supported by this inspector.
  virtual bool Supports(const Entity &entity) const = 0;

  // Renders the component-specific UI.
  virtual void OnImGuiRender(Entity &entity) = 0;
};

} // namespace Aether
