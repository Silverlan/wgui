// SPDX-FileCopyrightText: (c) 2026 Silverlan <opensource@pragma-engine.com>
// SPDX-License-Identifier: MIT

module;

#include <exprtk.hpp>

module pragma.gui;

import :numeric_constraints;

static std::optional<double> parse_plain_number(std::string_view s)
{
	while(!s.empty() && std::isspace(static_cast<unsigned char>(s.front())))
		s.remove_prefix(1);
	while(!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))
		s.remove_suffix(1);
	if(!s.empty() && s.front() == '+')
		s.remove_prefix(1);
	if(s.empty())
		return {};
	double v;
	auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
	if(ec != std::errc {} || ptr != s.data() + s.size())
		return {};
	return v;
}

std::optional<double> pragma::gui::NumericConstraints::Parse(std::string_view text) const
{
	auto v = parse_plain_number(text); // fast path
	if(!v && allowExpressions) {
		using T = double;
		typedef exprtk::symbol_table<T> symbol_table_t;
		typedef exprtk::expression<T> expression_t;
		typedef exprtk::parser<T> parser_t;

		std::string str {text};
		symbol_table_t symbolTable;
		symbolTable.add_constants();
		symbolTable.add_function("deg", +[](double x) -> double { return math::rad_to_deg(x); });
		symbolTable.add_function("rad", +[](double x) -> double { return math::deg_to_rad(x); });

		expression_t expression;
		expression.register_symbol_table(symbolTable);
		parser_t parser;
		if(parser.compile(str, expression))
			v = expression.value();
	}
	if(!v || !std::isfinite(*v))
		return {};
	return v;
}

double pragma::gui::NumericConstraints::Normalize(double v) const
{
	auto lo = min;
	auto hi = max;
	if(integerOnly) {
		v = std::round(v);
		if(lo)
			lo = std::ceil(*lo);
		if(hi)
			hi = std::floor(*hi);
	}
	else if(maxDecimals) {
		auto f = std::pow(10.0, *maxDecimals);
		v = std::round(v * f) / f;
	}
	if(step && *step > 0.0) {
		auto origin = min.value_or(0.0);
		v = origin + std::round((v - origin) / *step) * *step;
	}
	if(lo)
		v = std::max(v, *lo);
	if(hi)
		v = std::min(v, *hi);
	return v == 0.0 ? 0.0 : v;
}

bool pragma::gui::NumericConstraints::IsInRange(double v) const { return (!min || v >= *min) && (!max || v <= *max); }

std::string pragma::gui::NumericConstraints::Format(double v) const { return integerOnly ? std::format("{:.0f}", v) : std::format("{}", v); }

bool pragma::gui::NumericConstraints::IsPartialNumber(std::string_view s) const
{
	auto allowNegative = !min || *min < 0.0;
	size_t i = 0;
	if(i < s.size() && (s[i] == '-' || s[i] == '+')) {
		if(s[i] == '-' && !allowNegative)
			return false;
		++i;
	}
	while(i < s.size() && std::isdigit(static_cast<unsigned char>(s[i])))
		++i;
	if(i < s.size() && s[i] == '.') {
		if(integerOnly)
			return false;
		auto begin = ++i;
		while(i < s.size() && std::isdigit(static_cast<unsigned char>(s[i])))
			++i;
		if(maxDecimals && i - begin > *maxDecimals)
			return false;
	}
	return i == s.size();
}
