// SPDX-FileCopyrightText: (c) 2026 Silverlan <opensource@pragma-engine.com>
// SPDX-License-Identifier: MIT

export module pragma.gui:numeric_constraints;

export import std.compat;

export namespace pragma::gui {
	struct DLLWGUI NumericConstraints {
		std::optional<double> min, max;
		std::optional<double> step;
		std::optional<uint8_t> maxDecimals;
		bool integerOnly = false;
		bool allowExpressions = true;
		bool clampOnCommit = true;

		std::optional<double> Parse(std::string_view text) const;
		double Normalize(double v) const;
		bool IsInRange(double v) const;
		std::string Format(double v) const;
		bool IsPartialNumber(std::string_view s) const;
	};
}
