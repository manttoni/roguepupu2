#pragma once

#include "external/entt/entt.hpp"
#include "game/Light.hpp"
#include "game/world/Grid.hpp"
#include "game/world/Position.hpp"

namespace Game::System::Vision
{
	bool blocks_sight(
		const entt::registry& registry,
		const World::Grid& grid,
		World::GlobalPosition position);

	bool los(
		const entt::registry& registry,
		const World::Grid& grid,
		World::GlobalPosition a,
		World::GlobalPosition b);
	// Faces of an opaque cell reachable from the given light source or observer.
	Light::FaceMask reachable_faces(
		const entt::registry& registry,
		const World::Grid& grid,
		World::GlobalPosition cell,
		World::GlobalPosition from);

	void update_vision(
		entt::registry& registry,
		const World::Grid& grid,
		entt::entity entity);
}
