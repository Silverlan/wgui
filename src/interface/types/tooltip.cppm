// SPDX-FileCopyrightText: (c) 2019 Silverlan <opensource@pragma-engine.com>
// SPDX-License-Identifier: MIT

export module pragma.gui:types.tooltip;

import :handle;
import :types.base;
import :types.flexbox;
import :types.text;
import pragma.string.unicode;

export namespace pragma::gui::types {
	class DLLWGUI WITooltip : public WIBase {
	  protected:
		WIHandle m_hText;
		WIHandle m_hContents;
	  public:
		WITooltip();
		virtual void Initialize() override;
		void SetText(const string::Utf8StringArg &text);
		const string::Utf8String &GetText() const;
		void ValidateLayout();
	};
}
