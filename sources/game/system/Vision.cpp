#include "game/system/Vision.hpp"
#include "game/Query.hpp"
#include "game/component/Runtime.hpp"
#include "game/entity/Entity.hpp"

#include <cstdint>
#include <cstdlib>

namespace Game::System::Vision
{
	bool blocks_sight(
		const entt::registry& registry,
		const World::Grid& grid,
		World::GlobalPosition position)
	{
		const auto* cell = grid.find_cell(position);
		if (!cell || cell->form == Enum::Form::Wall)
			return true;

		return !Query::find_all(
			registry,
			Component::Value::Position{position},
			Component::Value::CollisionVision{true}).empty();
	}

	bool los(
		const entt::registry& registry,
		const World::Grid& grid,
		World::GlobalPosition a,
		World::GlobalPosition b)
	{
		// Both endpoints must exist, but may be opaque.
		if (!grid.find_cell(a) || !grid.find_cell(b))
			return false;

		const int step_x = (b.x > a.x) - (b.x < a.x);
		const int step_y = (b.y > a.y) - (b.y < a.y);

		// Cast before subtraction to avoid overflowing an int.
		const auto dx = std::abs(static_cast<std::int64_t>(b.x) - a.x);
		const auto dy = std::abs(static_cast<std::int64_t>(b.y) - a.y);

		auto decision = dy - dx;
		auto position = a;

		while (position != b)
		{
			if (decision == 0)
			{
				// Crossing a corner: check both neighboring cells.
				if (blocks_sight(registry, grid, {position.y, position.x + step_x})
					|| blocks_sight(registry, grid, {position.y + step_y, position.x}))
					return false;

				position.x += step_x;
				position.y += step_y;
				decision += 2 * (dy - dx);
			}
			else if (decision < 0)
			{
				position.x += step_x;
				decision += 2 * dy;
			}
			else
			{
				position.y += step_y;
				decision -= 2 * dx;
			}

			// Neither endpoint is checked for opacity.
			if (position != b && blocks_sight(registry, grid, position))
				return false;
		}

		return true;
	}

	Light::FaceMask reachable_faces(
		const entt::registry& registry,
		const World::Grid& grid,
		World::GlobalPosition cell,
		World::GlobalPosition from)
	{
		if (from == cell)
			return Light::All;

		Light::FaceMask faces = 0;
		const auto consider = [&](Light::Face face, World::GlobalPosition adjacent)
		{
			// Trace to the open cell in front of this face. A wall face
			// against another wall is neither visible nor lit from that side.
			if (!blocks_sight(registry, grid, adjacent) && los(registry, grid, from, adjacent))
				faces |= face;
		};

		// An oblique angle can reach both front-facing sides, regardless
		// of which axis the ray to the wall's center happens to enter on.
		if (from.y < cell.y)
			consider(Light::North, {cell.y - 1, cell.x});
		if (from.x > cell.x)
			consider(Light::East, {cell.y, cell.x + 1});
		if (from.y > cell.y)
			consider(Light::South, {cell.y + 1, cell.x});
		if (from.x < cell.x)
			consider(Light::West, {cell.y, cell.x - 1});

		return faces;
	}

	void update_vision(
		entt::registry& registry,
		const World::Grid& grid,
		entt::entity entity)
	{
		const auto& position =
			registry.get<Component::Value::Position>(entity).value;

		const auto vision_range =
			registry.get<Component::Value::VisionRange>(entity).value;

		const auto nearby_positions =
			World::nearby(position, vision_range);

		if (!registry.all_of<Component::Runtime::Vision>(entity))
			registry.emplace<Component::Runtime::Vision>(entity);

		auto& vision_cache =
			registry.get<Component::Runtime::Vision>(entity);

		auto& visible_positions = vision_cache.visible_positions;
		auto& visible_entities = vision_cache.visible_entities;

		visible_positions.clear();
		visible_entities.clear();

		for (const auto& np : nearby_positions)
		{
			if (!los(registry, grid, position, np))
				continue;

			visible_positions.push_back(np);
			// A successful line-of-sight check guarantees the cell is loaded.
			vision_cache.remembered_cells.insert_or_assign(np, *grid.find_cell(np));

			const auto entities = Query::find_all(
				registry,
				Component::Value::Position{np});

			for (const auto e : entities)
			{
				// TODO: Apply invisibility and other perception rules.
				visible_entities.push_back(e);
			}
		}

		vision_cache.seen_positions.insert(
			visible_positions.begin(),
			visible_positions.end());
	}
}
