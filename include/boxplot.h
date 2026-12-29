#ifndef BOX_PLOT_H_
#define BOX_PLOT_H_

#include <cmath>
#include <array>
#include <string_view>

namespace box_plot{

	template<size_t N>
	std::string_view draw(double min, double max, std::array<double, 5> const &bp, std::array<char, N> &line){
		char const BLANK	= ' ';
		char const MEDIAN	= '|';
		char const TAIL		= '-';
		char const FILL		= '#';

		if (line.empty())
			return "";

		if (bp[0] == 0 && bp[4] == 0) // zero row
			return "";

		auto const width = line.size();

		// 0. Fill
		for(size_t i = 0; i < line.size(); ++i)
			line[i] = BLANK;

		double const range = max - min;

		if (range <= 0.0){
			line[0] = MEDIAN;
			return { line.data(), line.size() };
		}

		auto q = [&](size_t index){
			auto const v = bp[index];
			auto const t = (v - min) / range;
			auto const clamped = std::clamp(t, 0.0, 1.0);

			return static_cast<size_t>(std::lround(clamped * static_cast<double>(width - 1)));
		};

		// 1. Whiskers
		for(size_t i = q(0); i <= q(4); ++i)
			line[i] = TAIL;

		// 2. Box
		for(size_t i = q(1); i <= q(3); ++i)
			line[i] = FILL;

		// 3. Median
		line[ q(2) ] = MEDIAN;

		return { line.data(), line.size() };
	}

	template<size_t N>
	auto draw(std::array<double, 5> const &bp, std::array<char, N> &line){
		return draw(bp[0], bp[4], bp, line);
	}

} // namespace box_plot

#endif

