#pragma once
#include "utils/Log.hpp"

#include <cmath>
#include <algorithm>
#include <array>
#include <string>
#include <ncurses.h>
#include <nlohmann/json_fwd.hpp>

namespace Ncurses
{
	struct Color
	{
		using ID = short;

		int r = 0;
		int g = 0;
		int b = 0;

		Color() = default;
		Color(const int r, const int g, const int b) : r(r), g(g), b(b) {}

		explicit Color(int id);
		Color(const std::array<int, 3>& rgb) : r(rgb.at(0)), g(rgb.at(1)), b(rgb.at(2)) {}

		bool operator==(const Color& other) const = default;
		inline Color& operator+=(const Color& other) noexcept
		{
			r = std::clamp(r + other.r, 0, 5);
			g = std::clamp(g + other.g, 0, 5);
			b = std::clamp(b + other.b, 0, 5);
			return *this;
		}
		ID id() const
		{
			return static_cast<ID>(16 + r * 36 + g * 6 + b);
		}
		inline std::string markup() const
		{
			return "{" + std::to_string(r) + "," + std::to_string(g) + "," + std::to_string(b) + "}";
		}
		static bool is_markup(const std::string& str, size_t idx);
		static Color from_markup(const std::string& str, size_t idx);

		static inline void init()
		{
			constexpr int palette_size = 6 * 6 * 6;
			constexpr std::array<ID, 6> levels{
				0, 20, 80, 180, 320, 500
			};

			Log::info() << "Color palette size: " << palette_size;

			Log::info() << "Possible foreground/background combinations: "
				<< palette_size * palette_size;

			for (size_t r = 0; r < 6; ++r)
			{
				for (size_t g = 0; g < 6; ++g)
				{
					for (size_t b = 0; b < 6; ++b)
					{
						Color c{
							static_cast<int>(r),
								static_cast<int>(g),
								static_cast<int>(b)};
						init_color(
							c.id(),
							levels[r],
							levels[g],
							levels[b]);
					}
				}
			}
		}
	};

	std::ostream& operator<<(std::ostream& os, const Color& color);
	void from_json(const nlohmann::json& data, Color& color);
}
