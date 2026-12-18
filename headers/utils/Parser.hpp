#pragma once

#include <charconv>
#include <utility>
#include <filesystem>
#include "ncurses/Color.hpp"
#include "game/Dice.hpp"
#include "nlohmann/json.hpp"

#include "utils/Random.hpp"
#include "utils/Range.hpp"
#include "utils/JsonUtils.hpp"

namespace CaveGenerator { struct Data; };
namespace Parser
{
	using Json = nlohmann::json;

	Ncurses::Color parse_color(const Json& data);
	void parse_area_generation_conf(const std::string& conf_id, CaveGenerator::Data& data);
	void parse_area_generation_conf(const Json& conf, CaveGenerator::Data& data);

	template<typename T>
		Range<T> parse_range(const Json& data)
		{
			if (data.is_number())
			{
				const T n = data.get<T>();
				return {n, n};
			}
			else if (data.is_string())
			{
				const auto str = data.get<std::string>();
				const char* end = str.data() + str.size();

				T min{}, max{};
				const auto [separator, min_error] = std::from_chars(str.data(), end, min);
				if (min_error != std::errc{} || separator == end || *separator != '-')
					throw std::runtime_error("Invalid range: " + str);

				const auto [parsed_end, max_error] = std::from_chars(separator + 1, end, max);
				if (max_error != std::errc{} || parsed_end != end || min > max)
					throw std::runtime_error("Invalid range: " + str);

				return { min, max };
			}
			else if (data.is_array())
			{
				if (data.size() != 2 || !data[0].is_number() || !data[1].is_number())
					throw std::runtime_error("Invalid range: " + data.dump(4));
				const T min = data[0].get<T>();
				const T max = data[1].get<T>();
				if (min > max)
					throw std::runtime_error("Invalid range: " + data.dump(4));
				return { min, max };
			}
			else if (data.contains("range"))
				return parse_range<T>(data["range"]);
			throw std::runtime_error("Unsupported range format: " + data.dump(4));
		}
};

