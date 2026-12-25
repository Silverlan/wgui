// SPDX-FileCopyrightText: (c) 2026 Silverlan <opensource@pragma-engine.com>
// SPDX-License-Identifier: MIT

export module pragma.gui:types.flexbox;

export import :types.base;

export namespace pragma::gui::types {
	struct DLLWGUI BoxOffsets {
		int32_t left = 0;
		int32_t top = 0;
		int32_t right = 0;
		int32_t bottom = 0;
		void Set(Edge edge, int32_t offset);
		int32_t Get(Edge edge) const;
	};

	struct DLLWGUI ChildLayout {
		BoxOffsets margin;
		float flex = 0.0f;
	};

	enum class FlexDirection : uint8_t { Horizontal, Vertical };
	class DLLWGUI BaseBox : public WIBase {
	  public:
		enum class BoxStateFlags : uint8_t {
			None = 0,
			SkipSizeUpdateSchedule = 1,
			SizeUpdateRequired = SkipSizeUpdateSchedule << 1,
			FixedWidth = SizeUpdateRequired << 1,
			FixedHeight = FixedWidth << 1,
			AutoSizeActivated = FixedHeight << 1,
			IsUpdating = AutoSizeActivated << 1,
		};

		BaseBox();

		void Initialize() override;
		void OnSkinApplied() override;

		bool IsBackgroundElement(const WIBase &el) const;
		void SizeToContents(bool x = true, bool y = true, ChangeSource changeSource = ChangeSource::Content) override;

		void SetSpacing(int32_t spacing);
		int32_t GetSpacing() const { return m_spacing; }

		int32_t GetInnerWidth() const override;

		void SetPadding(int32_t left, int32_t top, int32_t right, int32_t bottom);
		void SetPadding(Edge edge, int32_t padding);
		const BoxOffsets &GetPadding() const { return m_padding; }
		int32_t GetPadding(Edge edge) const;

		void SetChildMargin(const WIBase &el, int32_t left, int32_t top, int32_t right, int32_t bottom);
		BoxOffsets GetChildMargin(const WIBase &el) const;

		void SetChildFlex(WIBase &el, float flex);
		float GetChildFlex(const WIBase &el) const;

		void SetFixedWidth(bool fixed);
		void SetFixedHeight(bool fixed);
		void SetFixedSize(bool fixed);
		void SetAutoSizeActivated(bool activated, bool updateImmediately = true);

		virtual bool IsHorizontalBox() const = 0;
		virtual bool IsVerticalBox() const = 0;
		virtual bool HasAlignedAnchor(WIBase *el, FlexDirection flexDirection) const = 0;
		virtual bool HasAlignedAnchor(WIBase *el) const = 0;
	  protected:
		void OnChildAdded(WIBase *child) override;
		void OnChildRemoved(WIBase *child) override;

		void OnChildSizeChanged(WIBase &child, const Vector2i &oldSize, ChangeSource changedSource) override;
		void OnChildDeleted(WIBase &child) override;
		void OnChildVisibilityChanged(WIBase &child, bool visible) override;

		void OnSizeChanged(const Vector2i &oldSize, ChangeSource changedSource) override;
		void OnRemove() override;

		void UpdateNonAnchoredSize(const Vector2i &curSize, const Vector2i &size);
		void UpdateSize(const Vector2i &size);
		void UpdateWidth(int32_t w);
		void UpdateHeight(int32_t h);

		void SetSkipSizeUpdateSchedule(bool set);
		bool GetSkipSizeUpdateSchedule() const;

		void SetSizeUpdateRequired(bool set);
		bool GetSizeUpdateRequired() const;

		void SetFixedWidthValue(bool set);
		bool GetFixedWidth() const;

		void SetFixedHeightValue(bool set);
		bool GetFixedHeight() const;

		void SetAutoSizeActivatedValue(bool set);
		bool GetAutoSizeActivated() const;
	  protected:
		BoxStateFlags m_boxStateFlags = BoxStateFlags::None;

		std::optional<std::pair<bool, bool>> m_autoSizeRestore;

		int32_t m_spacing = 0;
		BoxOffsets m_padding;

		std::unordered_map<const WIBase *, ChildLayout> m_childLayout;
	};

	enum class FlexAlign : uint8_t { Start, Center, End, Stretch };
	enum class FlexJustify : uint8_t { Start, Center, End, SpaceBetween, SpaceEvenly };

	class DLLWGUI FlexBox : public BaseBox {
	  public:
		FlexBox();
		bool IsHorizontalBox() const override;
		bool IsVerticalBox() const override;
		bool HasAlignedAnchor(WIBase *el, FlexDirection flexDirection) const override;
		bool HasAlignedAnchor(WIBase *el) const override;
		void SetFlexDirection(FlexDirection direction);
		FlexDirection GetFlexDirection() const;
		FlexDirection GetFlexCrossDirection() const;
		void ApplyStyle(Style &style) override;

		void SetAlignItems(FlexAlign align);
		[[nodiscard]] FlexAlign GetAlignItems() const { return m_alignItems; }

		void SetJustifyContent(FlexJustify justify);
		[[nodiscard]] FlexJustify GetJustifyContent() const { return m_justifyContent; }
	  protected:
		void DoUpdate() override;
		FlexDirection m_direction = FlexDirection::Horizontal;
		FlexAlign m_alignItems = FlexAlign::Stretch;
		FlexJustify m_justifyContent = FlexJustify::Start;
	};
}
