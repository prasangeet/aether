
#pragma once

#include <AetherEditor/UI/Inspectors/IComponentInspector.hpp>

namespace Aether {

class TransformComponentInspector final : public IComponentInspector {
public:
  bool Supports(const Entity &entity) const override;

  void OnImGuiRender(Entity &entity) override;
};

} // namespace Aether
