#pragma once

#include <chrono>
#include <filesystem>
#include <string>
#include <utility>

#include <gtest/gtest.h>

class TempDirectoryTest : public ::testing::Test
{
	protected:
		std::filesystem::path directory;

		void SetUp() override
		{
			const auto root = std::filesystem::temp_directory_path();
			const auto stamp = std::chrono::steady_clock::now()
				.time_since_epoch().count();
			for (int suffix = 0; ; ++suffix)
			{
				auto candidate = root / ("roguepupu2-test-"
					+ std::to_string(stamp) + "-" + std::to_string(suffix));
				if (std::filesystem::create_directory(candidate))
				{
					directory = std::move(candidate);
					break;
				}
			}
		}

		void TearDown() override
		{
			std::error_code error;
			if (!directory.empty())
				std::filesystem::remove_all(directory, error);
		}
};
