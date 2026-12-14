// SPDX-FileCopyrightText: (c) 2019 Silverlan <opensource@pragma-engine.com>
// SPDX-License-Identifier: MIT

module;

#include "util_enum_flags.hpp"

export module pragma.gui:types.text_entry_base;

import :handle;
export import :numeric_constraints;
import :text_tags;
import :types.base;
import pragma.string.unicode;

export namespace pragma::gui::types {
	class WIRect;
	class WIText;
	class DLLWGUI WITextEntryBase : public WIBase {
	  public:
		enum class StateFlags : uint32_t {
			None = 0u,
			MultiLine = 1u,
			Editable = MultiLine << 1u,
			Selectable = Editable << 1u,
		};

		WITextEntryBase();
		~WITextEntryBase() override;
		void Initialize() override;
		void Think(const std::shared_ptr<prosper::IPrimaryCommandBuffer> &drawCmd) override;
		void RequestFocus() override;
		void OnFocusGained() override;
		void OnFocusKilled() override;

		void SetInputHidden(bool b);
		bool IsInputHidden() const;
		string::Utf8StringView GetText() const;
		WIText *GetTextElement();
		virtual void SetText(const string::Utf8StringArg &text);
		void SetText(const LocalizedString &str);
		void InsertText(const string::Utf8StringArg &instext, int pos);
		void InsertText(const string::Utf8StringArg &text);
		util::EventReply MouseCallback(platform::MouseButton button, platform::KeyState state, platform::Modifier mods) override;
		util::EventReply KeyboardCallback(platform::Key key, int scanCode, platform::KeyState state, platform::Modifier mods) override;
		util::EventReply CharCallback(unsigned int c, platform::Modifier mods = platform::Modifier::None) override;
		util::EventReply OnDoubleClick() override;
		int GetCaretPos() const;
		void SetCaretPos(int pos);
		WIBase *GetCaretElement();

		void SetColor(float r, float g, float b, float a = 1.f) override;
		using WIBase::SetColor;

		bool IsMultiLine() const;
		void SetMultiLine(bool bMultiLine);
		bool IsEditable() const;
		void SetEditable(bool bEditable);
		bool IsSelectable() const;
		void SetSelectable(bool bSelectable);

		void GetSelectionBounds(int *start, int *end) const;
		void SetSelectionBounds(int start, int end);
		void ClearSelection();
		bool RemoveSelectedText();
		void OnEnter();
		void SetMaxLength(int length);
		int GetMaxLength() const;
		void SetEntryFieldElement(WIBase *el);
	  protected:
		void ApplyText(const DisplayText &text);
		void OnSizeChanged(const Vector2i &oldSize, ChangeSource changeSource) override;
		virtual bool IsInsertAllowed(std::string_view insert, int pos, bool replaceSelection) const { return true; }
		void Commit();
		virtual void OnCommit() {};
		virtual void OnTextContentsChanged();
		std::string BuildInsertCandidate(std::string_view insert, int pos, bool replaceSelection) const;
		void InsertTextUnchecked(const string::Utf8StringArg &text, int pos);
		std::shared_ptr<WITextDecorator> m_selectionDecorator = nullptr;
		WIHandle m_hText;
		WIHandle m_hCaret;
		WIHandle m_hEntryFieldElement;
		CallbackHandle m_cbUpdateText;
		int m_maxLength;
		int m_posCaret;
		StateFlags m_stateFlags = static_cast<StateFlags>(math::to_integral(StateFlags::Editable) | math::to_integral(StateFlags::Selectable));
		double m_tBlink;
		int m_selectStart;
		int m_selectEnd;
		bool m_bWasDoubleClick = false;
		bool m_pendingCommit = false;
		int GetCharPos(int x, int y) const;
		int GetCharPos() const;
		int GetLineFromPos(int pos);
		void SetSelectionStart(int pos);
		void SetSelectionEnd(int pos);
		void UpdateSelection();
		std::pair<string::LineIndex, string::LineIndex> GetLineInfo(int pos, string::Utf8StringView &outLine, int *lpos) const;
		void UpdateTextPosition();
		virtual void OnTextChanged(const string::Utf8String &text, bool changedByUser);
		void OnTextChanged(bool changedByUser);
	};

	class DLLWGUI WINumericEntryBase : public WITextEntryBase {
	public:
		WINumericEntryBase();
		void Initialize() override;

		const NumericConstraints &GetConstraints() const { return m_constraints; }
		void SetConstraints(const NumericConstraints &c);
		void SetRange(std::optional<double> min, std::optional<double> max);
		void SetIntegerOnly(bool b);

		double GetValue() const { return m_value; }
		void SetValue(double v, bool changedByUser = false);
		void Step(int direction, platform::Modifier mods = {});

		using WITextEntryBase::SetText;
		void SetText(const string::Utf8StringArg &text) override;
	protected:
		bool IsInsertAllowed(std::string_view insert, int pos, bool replaceSelection) const override;
		void OnCommit() override;
		util::EventReply KeyboardCallback(platform::Key key, int scanCode, platform::KeyState state, platform::Modifier mods) override;
	private:
		void RefreshText();
		NumericConstraints m_constraints;
		double m_value = 0.0;
	};
};
export {
	REGISTER_ENUM_FLAGS(pragma::gui::types::WITextEntryBase::StateFlags)
}
