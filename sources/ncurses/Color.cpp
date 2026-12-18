#include <nlohmann/json.hpp>
#include <optional>
#include <stdexcept>
#include <string_view>
#include "ncurses/Color.hpp"

namespace Ncurses
{
	namespace
	{
		std::optional<Color> parse_color_markup(std::string_view text)
		{
			if (!text.starts_with('{'))
				return std::nullopt;
			text.remove_prefix(1);

			Color color;
			int* const channels[] = {&color.r, &color.g, &color.b};
			for (size_t i = 0; i < 3; ++i)
			{
				if (text.empty() || text.front() < '0' || text.front() > '9')
					return std::nullopt;
				do
				{
					// The previous value is at most 5, so this cannot overflow.
					*channels[i] = *channels[i] * 10 + (text.front() - '0');
					if (*channels[i] > 5)
						return std::nullopt;
					text.remove_prefix(1);
				}
				while (!text.empty() && text.front() >= '0' && text.front() <= '9');

				if (!text.starts_with(i == 2 ? '}' : ','))
					return std::nullopt;
				text.remove_prefix(1);
			}
			return color;
		}
	}

	bool Color::is_markup(const std::string& str, size_t idx)
	{
		if (idx >= str.size())
			return false;
		const auto tail = std::string_view(str).substr(idx);
		return tail.starts_with("{reset}") || parse_color_markup(tail).has_value();
	}

	Color Color::from_markup(const std::string& str, size_t idx)
	{
		if (idx < str.size())
			if (auto color = parse_color_markup(std::string_view(str).substr(idx)))
				return *color;
		throw std::runtime_error("Invalid color markup");
	}

	Color::Color(const int id)
	{
		if (id < 16 || id > 231)
		{
			throw std::out_of_range("Color id must be 16–231, but is: " + std::to_string(id));
		}

		const int index = id - 16;
		r = index / 36;
		g = (index / 6) % 6;
		b = index % 6;
	}

	void from_json(const nlohmann::json& data, Color& color)
	{
		if (data.is_number_integer())
		{
			const bool valid_id = data.is_number_unsigned()
				? data.get<nlohmann::json::number_unsigned_t>() >= 16u &&
					data.get<nlohmann::json::number_unsigned_t>() <= 231u
				: data.get<nlohmann::json::number_integer_t>() >= 16 &&
					data.get<nlohmann::json::number_integer_t>() <= 231;
			if (!valid_id)
				throw std::invalid_argument("Color id must be [16,231]");
			color = Color{data.get<int>()};
			return;
		}
		else if (!data.is_array() || data.size() != 3)
			throw std::invalid_argument(
				"Color must be an array of exactly 3 integers");

		for (const auto& channel : data)
		{
			if (!channel.is_number_integer()
				|| channel < 0 || channel > 5)
			{
				throw std::invalid_argument(
					"Color channels must be integers from 0 to 5");
			}
		}

		color.r = data.at(0).get<int>();
		color.g = data.at(1).get<int>();
		color.b = data.at(2).get<int>();
	}
	std::ostream& operator<<(std::ostream& os, const Color& color)
	{
		os <<
			"red: " << color.r << ", " <<
			"green: " << color.g << ", " <<
			"blue: " << color.b;
		return os;
	}
}
