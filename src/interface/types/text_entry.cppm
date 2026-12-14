// SPDX-FileCopyrightText: (c) 2019 Silverlan <opensource@pragma-engine.com>
// SPDX-License-Identifier: MIT

export module pragma.gui:types.text_entry;

import :handle;
export import :numeric_constraints;
import :types.base;

export namespace pragma::gui::types {
	class WIText;
	class WIRect;
	class WITextEntryBase;
	class DLLWGUI WITextEntry : public WIBase {
	  public:
		WITextEntry();
		~WITextEntry() override;
		void Initialize() override;
		void SetMouseInputEnabled(bool b) override;
		void SetKeyboardInputEnabled(bool b) override;
		void SizeToContents(bool x = true, bool y = true, ChangeSource changeSource = ChangeSource::User) override;
		void SetColor(float r, float g, float b, float a = 1.f) override;
		using WIBase::SetColor;
		using WIBase::SetSize;

		WIText *GetTextElement();
		void SetInputHidden(bool b);
		string::Utf8StringView GetText() const;
		void SetText(const string::Utf8StringArg &text);
		void InsertText(string::Utf8StringView instext, int pos);
		void InsertText(string::Utf8StringView text);
		int GetCaretPos() const;
		void SetCaretPos(int pos);
		WIBase *GetCaretElement();
		WITextEntryBase *GetTextEntryBaseElement();
		WIBase *GetContentsElement();
		virtual bool IsNumeric() const;
		bool IsMultiLine() const;
		void SetMultiLine(bool bMultiLine);
		bool IsEditable() const;
		virtual void SetEditable(bool bEditable);
		bool IsSelectable() const;
		void SetSelectable(bool bSelectable);
		void GetSelectionBounds(int *start, int *end) const;
		void SetSelectionBounds(int start, int end);
		void ClearSelection();
		void RemoveSelection();
		void SetEnterCallback(TCallback *callback);
		void RequestFocus() override;
		bool HasFocus() override;
		void SetMaxLength(int length);
		int GetMaxLength() const;
	  protected:
		WIHandle m_baseContainer;
		WIHandle m_hBase;
		WIHandle m_hContents;

		virtual void CreateBaseElement();
		void OnSizeChanged(const Vector2i &oldSize, ChangeSource changeSource) override;
		virtual void OnTextEntered();
		virtual void OnTextChanged(const string::Utf8String &text, bool changedByUser);
		virtual void OnContentsChanged();
	};

	class WINumericEntryBase;
	class DLLWGUI WINumericEntry : public WITextEntry {
	public:
		WINumericEntry();
		void Initialize() override;
		bool IsNumeric() const override;

		std::optional<double> GetMinValue() const;
		std::optional<double> GetMaxValue() const;

		WINumericEntryBase *GetNumericBase();
		const WINumericEntryBase *GetNumericBase() const;
		const NumericConstraints &GetConstraints() const;
		void SetConstraints(const NumericConstraints &c);
		void SetRange(std::optional<double> min, std::optional<double> max);
		void SetMinValue(std::optional<double> min = std::nullopt);
		void SetMaxValue(std::optional<double> max = std::nullopt);
		void SetIntegerOnly(bool b);
		double GetValue() const;
		void SetValue(double v);
		void SetStepArrowsEnabled(bool enabled);
	protected:
		void CreateBaseElement() override;
		void OnSizeChanged(const Vector2i &oldSize, ChangeSource changeSource) override;
		void UpdateArrowPositions();
		struct {
			WIHandle hUpArrow;
			WIHandle hDownArrow;
		} m_numeric;
	};
};
