// SPDX-FileCopyrightText: (c) 2019 Silverlan <opensource@pragma-engine.com>
// SPDX-License-Identifier: MIT

export module pragma.gui:types.dropdown_menu;

export import :handle;
export import :types.base;
export import :types.text_entry;
export import pragma.string.unicode;

export namespace pragma::gui::types {
	class WIText;
	class WIDropDownMenu;
	class DLLWGUI WIDropDownMenuOption : public WIBase {
	  public:
		friend WIDropDownMenu;
	  public:
		WIDropDownMenuOption();
		virtual ~WIDropDownMenuOption() override;
		virtual void Initialize() override;
		void SetValue(const std::string &val);
		const std::string &GetValue();
		void SetIndex(int idx);
		int GetIndex();
		void SetText(const string::Utf8StringArg &text);
		void SetText(const LocalizedString &str);
		const LocalizedString *GetLocaleText() const;
		string::Utf8StringView GetText() const;
		WIText *GetTextElement();
		virtual void OnCursorEntered() override;
		virtual void OnCursorExited() override;
		virtual void OnVisibilityChanged(bool bVisible) override;
		WIDropDownMenu *GetDropDownMenu();
		bool IsSelected() const;
	  protected:
		int m_index;

		bool m_selected = false;
		WIHandle m_hText;
		WIHandle m_dropDownMenu;
		std::string m_value;

		void UpdateTextPos();
		void SetDropDownMenu(WIDropDownMenu *menu);
		virtual void OnSizeChanged(const Vector2i &oldSize, ChangeSource changeSource) override;
	};

	class DLLWGUI WIDropDownMenu : public WIBase {
	  public:
		WIDropDownMenu();
		virtual ~WIDropDownMenu() override;
		virtual void Initialize() override;
		virtual void OnRemove() override;
		virtual void DoUpdate() override;
		void SetListItemCount(uint32_t n);
		void SelectOption(unsigned int idx);
		void SelectOption(const std::string &value);
		void SelectOptionByText(const string::Utf8StringArg &name);
		const WIDropDownMenuOption *FindOptionByValue(const std::string &value) const;
		WIDropDownMenuOption *FindOptionByValue(const std::string &value);
		bool HasOption(const std::string &value) const;
		void OnOptionSelected(WIDropDownMenuOption *option);
		void ClearSelectedOption();
		bool IsEditable() const;
		void SetEditable(bool bEditable);
		WITextEntry *GetTextEntry();
		const WITextEntry *GetTextEntry() const { return const_cast<WIDropDownMenu *>(this)->GetTextEntry(); }
		string::Utf8StringView GetText() const;
		std::string GetValue();
		int32_t GetSelectedOption() const;
		string::Utf8StringView GetOptionText(uint32_t idx);
		std::string GetOptionValue(uint32_t idx);
		void SetOptionText(uint32_t idx, const std::string &text);
		void SetOptionValue(uint32_t idx, const std::string &val);
		void SetText(const string::Utf8StringArg &text);
		unsigned int GetOptionCount();
		WIDropDownMenuOption *AddOption(const string::Utf8StringArg &option, const std::string &value);
		WIDropDownMenuOption *AddOption(const string::Utf8StringArg &option);
		WIDropDownMenuOption *AddOption(const LocalizedString &str, const std::string &value);
		WIDropDownMenuOption *AddOption(const LocalizedString &str);
		WIDropDownMenuOption *GetOptionElement(uint32_t idx);
		WIDropDownMenuOption *FindOptionSelectedByCursor();
		void ClearOptions();
		void SetOptions(const std::vector<std::string> &options);
		void SetOptions(const std::unordered_map<std::string, std::string> &options);
		void SetOptionOffset(unsigned int offset);
		void OpenMenu();
		void CloseMenu();
		void ScrollToOption(uint32_t offset, bool center = false);
		bool IsMenuOpen();
		void ToggleMenu();
		virtual util::EventReply MouseCallback(platform::MouseButton button, platform::KeyState state, platform::Modifier mods) override;
		virtual util::EventReply ScrollCallback(Vector2 offset, bool offsetAsPixels = false) override;
	  protected:
		WIDropDownMenuOption *AddTextOption(const DisplayText &text, const std::string &value);
		unsigned int m_numListItems;
		unsigned int m_listOffset;
		int m_selected;

		WIHandle m_hList;
		WIHandle m_hTextEntry;
		CallbackHandle m_cbListWindowUpdate;
		WIHandle m_hScrollBar;
		std::vector<WIHandle> m_options;

		void UpdateTextPos();
		void UpdateText();
		void OnSizeChanged(const Vector2i &oldSize, ChangeSource changeSource) override;
		void OnSkinChanged() override;
		void UpdateListWindow();
		void UpdateOptionItems(std::optional<uint32_t> oldOffset);
	};
};
