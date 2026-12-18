#pragma once

#include <cstdint>
#include <cstdlib>

#include "game/world/Position.hpp"
#include "ncurses/Color.hpp"

namespace Game::Light
{
	using FaceMask = std::uint8_t;
	enum Face : FaceMask
	{
		North = 1 << 0,
		East  = 1 << 1,
		South = 1 << 2,
		West  = 1 << 3,
		All   = North | East | South | West
	};

	// Palette IDs (16..231) fit in the low byte. Count each (color, faces)
	// pair separately so removing one light preserves the other faces.
	using Key = std::uint16_t;

	constexpr Key make_key(Ncurses::Color::ID color, FaceMask faces = All)
	{
		return static_cast<Key>((faces << 8) | static_cast<std::uint8_t>(color));
	}

	constexpr Ncurses::Color::ID color_id(Key key)
	{
		return key & 0xff;
	}

	constexpr FaceMask faces(Key key)
	{
		return static_cast<FaceMask>(key >> 8);
	}

	// For a center-to-center ray the longer axis determines the last step
	// into the cell. An exact corner crosses both edges in one step.
	inline FaceMask faces_toward(World::GlobalPosition cell, World::GlobalPosition from)
	{
		if (cell == from)
			return All;

		const auto dy = std::abs(static_cast<std::int64_t>(from.y) - cell.y);
		const auto dx = std::abs(static_cast<std::int64_t>(from.x) - cell.x);
		FaceMask mask = 0;
		if (dy >= dx)
			mask |= from.y < cell.y ? North : South;
		if (dx >= dy)
			mask |= from.x < cell.x ? West : East;
		return mask;
	}
}
