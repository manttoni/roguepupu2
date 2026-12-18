#pragma once
#include <cstddef>
#include <unordered_map>
#include <vector>
#include <unordered_set>
#include "game/world/Cell.hpp"
#include "game/world/Position.hpp"
#include "external/entt/fwd.hpp"

namespace Game::Component::Runtime
{
	struct Vision
	{
		std::vector<World::GlobalPosition> visible_positions;
		std::unordered_set<World::GlobalPosition> seen_positions;
		std::vector<entt::entity> visible_entities;
		std::unordered_map<World::GlobalPosition, World::Cell> remembered_cells;
	};
}
