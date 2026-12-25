// SPDX-FileCopyrightText: (c) 2019 Silverlan <opensource@pragma-engine.com>
// SPDX-License-Identifier: MIT

module;

#include "util_enum_flags.hpp"

export module pragma.gui:types.base;

export import :anchor;
export import :attachment;
export import :core;
import :draw_info;
import :draw_state;
export import :enums;
export import :handle;
export import pragma.platform;
export import pragma.prosper;
export import pragma.util;

#undef DrawState

export namespace pragma::gui {
	struct DLLWGUI WIFadeInfo {
		WIFadeInfo(float tFade) : timeLeft(tFade), removeOnFaded(false), alphaTarget(1.f) {}
		float timeLeft;
		float alphaTarget;
		bool removeOnFaded;
	};

	using ChronoTimePoint = util::Clock::time_point;
	using ChronoDuration = util::Clock::duration;

	enum class ChangeSource : uint8_t {
		User = 0,
		Layout,
		Content,

		Count,
	};

	enum class Alignment : uint8_t {
		None = 0,
		Start,
		Center,
		End,
		Fill,

		Count,
	};

	enum class ElementStateFlags : uint8_t {
		None = 0,
		Hover = 1,
		Pressed = Hover << 1,
		Focused = Pressed << 1,

		// Logical States
		Disabled = Focused << 1,
		Selected = Disabled << 1,
		Checked = Selected << 1,
		Error = Checked << 1,

		First = Hover,
		Last = Error,
	};

	DLLWGUI bool is_valid(const WIHandle &hEl);

	class WISkin;
	class WGUI;
	struct Style;
	namespace types {
		class WIRoot;
		class DLLWGUI WIBase : public util::CallbackHandler {
		  public:
			friend WGUI;
		  public:
			enum class StateFlags : uint64_t {
				None = 0u,
				AcceptMouseInputBit = 1u,
				AcceptKeyboardInputBit = AcceptMouseInputBit << 1u,
				AcceptScrollInputBit = AcceptKeyboardInputBit << 1u,
				MouseCheckEnabledBit = AcceptScrollInputBit << 1u,
				TrapFocusBit = MouseCheckEnabledBit << 1u,
				ShouldScissorBit = TrapFocusBit << 1u,
				UpdateScheduledBit = ShouldScissorBit << 1u,
				RemoveScheduledBit = UpdateScheduledBit << 1u,
				SkinAppliedBit = RemoveScheduledBit << 1u,
				ClickedBit = SkinAppliedBit << 1u,
				UpdateIfInvisibleBit = ClickedBit << 1u,
				IgnoreParentAlpha = UpdateIfInvisibleBit << 1u,
				RenderIfZeroAlpha = IgnoreParentAlpha << 1u,
				ThinkingEnabled = RenderIfZeroAlpha << 1u,
				ParentVisible = ThinkingEnabled << 1u,
				ParentUpdateIfInvisibleBit = ParentVisible << 1u,
				AutoSizeToContentsX = ParentUpdateIfInvisibleBit << 1u,
				AutoSizeToContentsY = AutoSizeToContentsX << 1u,
				IsBeingRemoved = AutoSizeToContentsY << 1u,
				IsBeingUpdated = IsBeingRemoved << 1u,
				IsBackgroundElement = IsBeingUpdated << 1u,
				FirstThink = IsBackgroundElement << 1u,
				IsBaseElement = FirstThink << 1u,
				DontRemoveOnParentRemoval = IsBaseElement << 1u,
				StencilEnabled = DontRemoveOnParentRemoval << 1u,
				FullyTransparent = StencilEnabled << 1u,
				ScheduleUpdateOnVisible = FullyTransparent << 1u,
				SkinCallbacksEnabled = ScheduleUpdateOnVisible << 1u,
				IsInThinkingList = SkinCallbacksEnabled << 1u,
				FileDropInputEnabled = IsInThinkingList << 1u,
				FileDropHover = FileDropInputEnabled << 1u,
				UpdateRequestedDuringUpdate = FileDropHover << 1u,
			};
			static void CalcBounds(const Mat4 &mat, int32_t w, int32_t h, Vector2i &outPos, Vector2i &outSize);

			WIBase();
			virtual ~WIBase();
			WIBase(const WIBase &) = delete;
			WIBase &operator=(const WIBase &) = delete;
			WGUI &GetSystem() const;
			virtual std::ostream &Print(std::ostream &stream) const;

			template<class TElement>
			WIHandle CreateChild()
			{
				TElement *pGUI = WGUI::GetInstance().Create<TElement>(this);
				return pGUI->GetHandle();
			}

			platform::Cursor::Shape GetCursor() const;
			void SetCursor(platform::Cursor::Shape cursor);
			void Resize();
			void SetSkin(std::string skin);
			void ResetSkin();
			WISkin *GetSkin();
			virtual void ApplyStyle(Style &style);
			std::optional<std::string> GetSkinName() const;
			void SetSkinCallbacksEnabled(bool enabled);
			const std::string &GetName() const;
			void SetName(const std::string &name);
			const std::shared_ptr<void> &GetUserData();
			const std::shared_ptr<void> &GetUserData2();
			const std::shared_ptr<void> &GetUserData3();
			const std::shared_ptr<void> &GetUserData4();
			void SetUserData(const std::shared_ptr<void> &userData);
			void SetUserData2(const std::shared_ptr<void> &userData);
			void SetUserData3(const std::shared_ptr<void> &userData);
			void SetUserData4(const std::shared_ptr<void> &userData);
			void SetShouldScissor(bool b);
			bool GetShouldScissor() const;
			void SetAlignment(Alignment alignment);
			void SetHorizontalAlignment(Alignment alignment);
			void SetVerticalAlignment(Alignment alignment);
			Alignment GetHorizontalAlignment() const;
			Alignment GetVerticalAlignment() const;
			void SetElementStateFlags(ElementStateFlags state);
			ElementStateFlags GetElementStateFlags() const;

			void SetElementState(ElementStateFlags state, bool enabled);
			bool IsElementStateEnabled(ElementStateFlags state) const;
			void CenterToParentX();
			void CenterToParentY();
			virtual void Initialize();
			void TrapFocus(bool b);
			bool IsFocusTrapped();
			virtual util::GString GetClass() const;
			TypeId GetTypeId() const;
			void CallOnRemove(CallbackHandle callback);
			// Anything with a higher z-position will be drawn in front of everything with a lower one.
			virtual void SetZPos(int zpos);
			int GetZPos() const;
			virtual void Think(const std::shared_ptr<prosper::IPrimaryCommandBuffer> &drawCmd);
			virtual bool HasFocus();
			virtual void RequestFocus();
			const util::PBoolProperty &GetFocusProperty() const;
			void KillFocus(bool bForceKill = false);
			virtual void OnFocusGained();
			virtual void OnFocusKilled();
			virtual void OnDescendantFocusGained(WIBase &el);
			virtual void OnDescendantFocusKilled(WIBase &el);
			const util::PBoolProperty &GetVisibilityProperty() const;
			bool IsVisible() const;
			bool IsParentVisible() const;
			bool IsSelfVisible() const;
			virtual void SetVisible(bool b);
			bool GetMouseInputEnabled() const;
			bool GetKeyboardInputEnabled() const;
			bool GetScrollInputEnabled() const;
			bool GetFileDropInputEnabled() const;
			bool GetMouseMovementCheckEnabled();
			virtual void SetMouseInputEnabled(bool b);
			virtual void SetKeyboardInputEnabled(bool b);
			virtual void SetScrollInputEnabled(bool b);
			virtual void SetFileDropInputEnabled(bool b);
			void SetMouseMovementCheckEnabled(bool b);
			void Update();
			virtual void SizeToContents(bool x = true, bool y = true, ChangeSource changeSource = ChangeSource::Content);
			const Vector2i &GetPos() const;
			Vector2 GetCenter() const;
			float GetCenterX() const;
			float GetCenterY() const;
			void SetCenterPos(const Vector2i &pos);
			void CenterToParent(bool applyAnchor = false);
			Vector2 GetHalfSize() const;
			float GetHalfWidth() const;
			float GetHalfHeight() const;
			int GetX() const;
			int GetY() const;
			int GetLeft() const;
			int GetTop() const;
			int GetRight() const;
			int GetBottom() const;
			void SetLeft(int32_t pos);
			void SetRight(int32_t pos);
			void SetTop(int32_t pos);
			void SetBottom(int32_t pos);
			Vector2i GetEndPos() const;
			void SetX(int x, ChangeSource changeSource = ChangeSource::User);
			void SetY(int y, ChangeSource changeSource = ChangeSource::User);
			void SetDimensionPos(Axis axis, int value, ChangeSource changeSource = ChangeSource::User);
			int32_t GetDimensionPos(Axis axis) const;
			void ApplyX(int x);
			void ApplyY(int y);
			void ApplyDimensionPos(Axis axis, int value);
			float GetAspectRatio() const;
			void SetWidth(int w, bool keepRatio = false, ChangeSource changeSource = ChangeSource::User);
			void SetHeight(int h, bool keepRatio = false, ChangeSource changeSource = ChangeSource::User);
			void SetDimensionSize(Axis axis, int value, bool keepRatio = false, ChangeSource changeSource = ChangeSource::User);
			int32_t GetDimensionSize(Axis axis) const;
			void ApplyWidth(int w);
			void ApplyHeight(int h);
			void ApplyDimensionSize(Axis axis, int value);
			Mat4 GetAbsolutePose() const;
			Vector2 GetAbsolutePos(const Vector2 &localPos, bool includeRotation = true) const;
			Vector2 GetAbsolutePos(bool includeRotation = true) const;
			void SetAbsolutePos(const Vector2 &pos);
			Vector2 GetRelativePos(const Vector2 &absPos) const;

			virtual int32_t GetInnerWidth() const { return GetWidth(); }
			virtual void OnParentChanged(WIBase *oldParent, WIBase *newParent) {}

			std::vector<WIHandle> *GetChildren();
			void GetChildren(const std::string &className, std::vector<WIHandle> &children);
			WIBase *GetFirstChild(const std::string &className);
			WIBase *GetFirstChildByName(const std::string &name);
			WIBase *GetChild(unsigned int idx);
			WIBase *GetChild(const std::string &className, unsigned int idx);
			WIBase *FindChildByName(const std::string &name);
			void FindChildrenByName(const std::string &name, std::vector<WIHandle> &children);
			WIBase *FindDescendantByName(const std::string &name);
			void FindDescendantsByName(const std::string &name, std::vector<WIHandle> &children);
			void GetPos(int &x, int &y) const;
			void SetPos(const Vector2i &pos);
			void SetPos(int x, int y, ChangeSource changeSource = ChangeSource::User);
			void ApplyPos(const Vector2i &pos);
			void ApplyPos(int x, int y);
			math::intersection::Intersect IsInBounds(int x, int y, int w = 0, int h = 0) const;
			const Color &GetColor() const;
			const std::shared_ptr<util::ColorProperty> &GetColorProperty() const;
			void SetColor(const Vector4 &col);
			void SetColor(const Color &col);
			virtual void SetColor(float r, float g, float b, float a = 1.f);
			float GetAlpha() const;
			virtual void SetAlpha(float alpha);
			float GetLocalAlpha() const { return m_localAlpha; }
			void SetLocalAlpha(float a);
			int GetWidth() const;
			int GetHeight() const;
			const Vector2i &GetSize() const;
			void GetSize(int &w, int &h);
			void SetSize(const Vector2i &size);
			void SetSize(int x, int y, ChangeSource changeSource = ChangeSource::User);
			void ApplySize(const Vector2i &size);
			void ApplySize(int x, int y);

			int32_t GetMinWidth() const;
			int32_t GetMinHeight() const;
			void SetMinWidth(int32_t w);
			void SetMinHeight(int32_t h);
			void SetMinSize(Vector2i size);
			std::optional<int32_t> GetMaxWidth() const;
			std::optional<int32_t> GetMaxHeight() const;
			void SetMaxWidth(std::optional<int32_t> w);
			void SetMaxHeight(std::optional<int32_t> h);
			void SetMaxSize(Vector2i size);
			int32_t ClampWidth(int32_t w) const;
			int32_t ClampHeight(int32_t h) const;
			std::pair<int32_t, int32_t> ClampSize(int32_t w, int32_t h) const;

			// Animation
			const Vector2 &GetRenderOffset() const;
			Vector2i GetRenderOffsetPx() const;
			void SetTranslate(Vector2 translate);
			Vector2 GetTranslate() const;
			void SetFlipOffset(Vector2 flipOffset);
			Vector2 GetFlipOffset() const;
			bool HasSettledLayout() const;

			virtual void Draw(int w, int h, std::shared_ptr<prosper::ICommandBuffer> &cmdBuf);
			void Draw(const DrawInfo &drawInfo, DrawState &drawState, const Vector2i &offsetParent, const Vector2i &scissorOffset, const Vector2i &scissorSize, const Vector2 &scale, uint32_t testStencilLevel = 0u);
			void Draw(const DrawInfo &drawInfo, DrawState &drawState);
			virtual void SetParent(WIBase *base, std::optional<uint32_t> childIndex = {});
			void SetParentAndUpdateWindow(WIBase *base, std::optional<uint32_t> childIndex = {});
			WIBase *GetParent() const;
			void RemoveChild(WIBase *child);
			void AddChild(WIBase *child, std::optional<uint32_t> childIndex = {});
			bool HasChild(WIBase *child);
			std::optional<uint32_t> FindChildIndex(WIBase &child) const;
			virtual Mat4 GetTransformPose(const Vector2i &origin, int w, int h, const Mat4 &poseParent, const Vector2 &scale = {1.f, 1.f}) const;
			Mat4 GetTransformPose(int w, int h, const Mat4 &poseParent) const;
			Mat4 GetTransformPose(int w, int h) const;
			Mat4 GetTranslationPose(const Vector2i &origin, int w, int h, const Mat4 &poseParent) const;
			Mat4 GetTranslationPose(int w, int h, const Mat4 &poseParent) const;
			Mat4 GetTranslationPose(int w, int h) const;
			Mat4 GetScaledMatrix(int w, int h, const Mat4 &poseParent) const;
			Mat4 GetScaledMatrix(int w, int h) const;
			bool PosInBounds(int x, int y) const;
			bool PosInBounds(const Vector2i &pos) const;
			const util::PBoolProperty &GetMouseInBoundsProperty() const;
			bool MouseInBounds() const;
			void ScheduleUpdate();
			bool IsUpdateScheduled() const;
			bool IsRemovalScheduled() const;
			virtual void OnCursorEntered();
			virtual void OnCursorExited();
			virtual void OnCursorMoved(int x, int y);
			virtual void OnFileDragEntered();
			virtual void OnFileDragExited();
			virtual util::EventReply OnFilesDropped(const std::vector<std::string> &files);
			bool IsFileHovering() const;
			void SetFileHovering(bool hover);
			virtual util::EventReply MouseCallback(platform::MouseButton button, platform::KeyState state, platform::Modifier mods);
			virtual util::EventReply OnDoubleClick();
			virtual util::EventReply JoystickCallback(const platform::Joystick &joystick, uint32_t key, platform::KeyState state);
			virtual util::EventReply KeyboardCallback(platform::Key key, int scanCode, platform::KeyState state, platform::Modifier mods);
			virtual util::EventReply CharCallback(unsigned int c, platform::Modifier mods = platform::Modifier::None);
			virtual util::EventReply ScrollCallback(Vector2 offset, bool offsetAsPixels = false);

			void ClampToBounds(Vector2i &pos) const;
			void ClampToBounds(Vector2i &pos, Vector2i &size) const;
			void GetAbsoluteVisibleBounds(Vector2i &pos, Vector2i &size, Vector2i *optOutParentPos = nullptr) const;
			void GetVisibleBounds(Vector2i &pos, Vector2i &size) const;
			void ClampToVisibleBounds(Vector2i &pos) const;
			void ClampToVisibleBounds(Vector2i &pos, Vector2i &size) const;

			void SetStencilEnabled(bool enabled);
			bool IsStencilEnabled() const;

			void SetIMETarget();
			void ClearIMETarget();

			void SetBackgroundElement(bool backgroundElement, bool autoAlignToParent = true);
			bool IsBackgroundElement() const;

			void SetBaseElement(bool baseElement);
			bool IsBaseElement() const;

			void InjectMouseMoveInput(int32_t x, int32_t y);
			util::EventReply InjectMouseInput(platform::MouseButton button, platform::KeyState state, platform::Modifier mods);
			util::EventReply InjectKeyboardInput(platform::Key key, int scanCode, platform::KeyState state, platform::Modifier mods);
			util::EventReply InjectCharInput(unsigned int c, platform::Modifier mods = platform::Modifier::None);
			util::EventReply InjectScrollInput(Vector2 offset, bool offsetAsPixels = false);

			void GetMousePos(int *x, int *y) const;
			void Remove();
			void RemoveSafely();
			void RemoveOnRemoval(WIBase *other);
			void FadeIn(float tFade = 0.25f, float alphaTarget = 1.f);
			void FadeOut(float tFade = 0.25f, bool removeOnFaded = false);
			bool IsFading() const;
			bool IsFadingIn() const;
			bool IsFadingOut() const;
			void SetIgnoreParentAlpha(bool ignoreParentAlpha);
			bool ShouldIgnoreParentAlpha() const;

			void SetThinkIfInvisible(bool bThinkIfInvisible);
			bool ShouldThinkIfInvisible() const;
			void SetRenderIfZeroAlpha(bool renderIfZeroAlpha);

			virtual std::string GetDebugInfo() const;

			bool IsDescendant(WIBase *el);
			bool IsDescendantOf(WIBase *el);
			bool IsAncestor(WIBase *el);
			bool IsAncestorOf(WIBase *el);

			std::vector<util::GString> &GetStyleClasses();
			void AddStyleClass(std::string_view className);
			void RemoveStyleClass(std::string_view className);
			bool HasStyleClass(std::string_view className) const;
			void ClearStyleClasses();
			void SetStyledStatesMask(ElementStateFlags mask);
			ElementStateFlags GetStyledStatesMask() const;
			bool HasStyleForState(ElementStateFlags state) const;

			void SetTooltip(const string::Utf8StringArg &msg);
			void SetTooltip(const LocalizedString &str);
			std::optional<string::Utf8String> GetTooltip() const;
			bool HasTooltip() const;

			WIAttachment *GetAttachment(const std::string &name);
			const WIAttachment *GetAttachment(const std::string &name) const;
			WIAttachment *AddAttachment(const std::string &name, const Vector2 &position = {});
			void SetAttachmentPos(const std::string &name, const Vector2 &position);
			const Vector2 *GetAttachmentPos(const std::string &name) const;
			const Vector2i *GetAbsoluteAttachmentPos(const std::string &name) const;
			const util::PVector2iProperty *GetAttachmentPosProperty(const std::string &name) const;

			void ClearAnchor();
			void SetAnchor(float left, float top, float right, float bottom);
			void SetAnchor(float left, float top, float right, float bottom, uint32_t refWidth, uint32_t refHeight);
			void SetAnchorHorizontal(float left, float right);
			void SetAnchorVertical(float top, float bottom);
			void SetAnchorCenter(int32_t offsetX = 0, int32_t offsetY = 0);
			void SetAnchorHorizontalCenter(int32_t offset = 0);
			void SetAnchorVerticalCenter(int32_t offset = 0);
			void SetAnchorEdgeEnabled(Anchor::Edge edge, bool enabled);
			bool IsAnchorEdgeEnabled(Anchor::Edge edge) const;
			bool HasHorizontalAnchor() const;
			bool HasVerticalAnchor() const;
			bool IsStretchedByAnchorX() const;
			bool IsStretchedByAnchorY() const;
			void AnchorWithMargin(uint32_t left, uint32_t top, uint32_t right, uint32_t bottom);
			void AnchorWithMargin(uint32_t margin);
			void SetAnchor(Anchor::Edge edge, float f);
			bool GetAnchor(float &outLeft, float &outTop, float &outRight, float &outBottom) const;
			bool GetAnchorPixelOffsets(float &outLeft, float &outTop, float &outRight, float &outBottom) const;
			bool HasAnchor() const;
			std::pair<Vector2, Vector2> GetAnchorBounds() const;
			std::pair<Vector2, Vector2> GetAnchorBounds(uint32_t refWidth, uint32_t refHeight) const;
			void SetAnchorOffset(Anchor::Edge edge, float offset);
			void UpdateAnchorTransform(bool positionOnly = false);

			uint32_t GetDepth() const { return m_depth; }

			WIBase *Wrap(const std::string &wrapperClass);
			bool Wrap(WIBase &wrapper);

			void SetAutoSizeToContents(bool x, bool y, bool updateImmediately = true);
			void SetAutoSizeToContents(bool autoSize);
			bool ShouldAutoSizeToContentsX() const;
			bool ShouldAutoSizeToContentsY() const;

			void EnableThinking();
			void DisableThinking();
			void SetThinkingEnabled(bool enabled);
			void ApplySkin(WISkin *skin = nullptr);
			void RefreshSkin();

			void SetRemoveOnParentRemoval(bool b);

			uint64_t GetIndex() const;

			void SetScale(const Vector2 &scale);
			void SetScale(float x, float y);
			const Vector2 &GetScale() const;
			const util::PVector2Property &GetScaleProperty() const;

			void ResetRotation();
			void SetRotation(math::Degree angle, const Vector2 &pivot);
			void SetRotation(const Mat4 &rotationMatrix);
			const Mat4 *GetRotationMatrix() const;

			WIBase *GetRootElement();
			const WIBase *GetRootElement() const { return const_cast<WIBase *>(this)->GetRootElement(); }
			WIRoot *GetBaseRootElement();
			const WIRoot *GetBaseRootElement() const { return const_cast<WIBase *>(this)->GetBaseRootElement(); }
			prosper::Window *GetRootWindow();
			const prosper::Window *GetRootWindow() const { return const_cast<WIBase *>(this)->GetRootWindow(); }

			void SetLocalRenderTransform(const math::ScaledTransform &transform);
			void ClearLocalRenderTransform();
			math::ScaledTransform *GetLocalRenderTransform();
			const math::ScaledTransform *GetLocalRenderTransform() const { return const_cast<WIBase *>(this)->GetLocalRenderTransform(); }
			void UpdateAutoSizeToContents(bool updateX = true, bool updateY = true);

			// Handles
			WIHandle GetHandle() const;
		  protected:
			virtual void OnSizeChanged(const Vector2i &oldSize, ChangeSource changedSource);
			virtual void OnPosChanged(const Vector2i &oldPos, ChangeSource changedSource);
			virtual void OnChildSizeChanged(WIBase &child, const Vector2i &oldSize, ChangeSource changedSource);
			virtual void OnChildPosChanged(WIBase &child, const Vector2i &oldPos, ChangeSource changedSource);
			virtual void OnChildDeleted(WIBase &child);
			virtual void OnChildVisibilityChanged(WIBase &child, bool visible);
			virtual void RefreshLocale() {}
			void InvalidateSkin();
			void ClampSize();
			void AddChild(WIBase *child, std::optional<uint32_t> childIndex, bool enableCheck);
			void InitializeAnchor(Anchor::EdgeFlags edges);
			void UpdateParentAlignment();
			virtual bool DoPosInBounds(const Vector2 &pos) const;
			Mat4 GetAbsolutePose(float x, float y) const;
			Mat4 GetRelativePose(float x, float y) const;
			void AbsolutePosToRelative(Vector2 &pos) const;
			void SetIndex(uint64_t idx);
			void UpdateParentAutoSizeToContents();
			void UpdateCursorMove(int x, int y);
			void ClearParent();
			void UpdateVisibilityUpdateState();
			virtual void OnSkinApplied();
			virtual void OnSkinChanged();
			virtual void OnFirstThink();
			virtual void DoUpdate();
			virtual util::EventReply OnMousePressed();
			virtual util::EventReply OnMouseReleased();
			virtual void UpdateTransparencyState();
			bool IsFullyTransparent() const;
			void UpdateVisibility();
			void UpdateParentThink();
			void UpdateAnchorOffsets(Anchor::EdgeFlags edges);
			uint64_t m_index = std::numeric_limits<uint64_t>::max();
			size_t m_lastThinkUpdateIndex = std::numeric_limits<size_t>::max();
			uint32_t m_depth = 0;
			StateFlags m_stateFlags = StateFlags::ShouldScissorBit;
			Alignment m_horizontalAlignment = Alignment::None;
			Alignment m_verticalAlignment = Alignment::None;
			ElementStateFlags m_elementStateFlags = ElementStateFlags::None;
			std::array<std::shared_ptr<void>, 4> m_userData;
			std::unique_ptr<math::ScaledTransform> m_localRenderTransform = nullptr;
			util::TSharedHandle<WIBase> m_handle {};
			util::GString m_class;
			std::string m_name;
			std::unique_ptr<Mat4> m_rotationMatrix = nullptr;
			std::optional<Anchor> m_anchor = {};
			std::unordered_map<std::string, std::shared_ptr<WIAttachment>> m_attachments = {};
			std::unique_ptr<WIFadeInfo> m_fade = nullptr;
			platform::Cursor::Shape m_cursor = {};
			Mat4 m_mvpLast = umat::identity();
			float m_localAlpha = 1.f;
			Vector4 m_colorLast = {0.f, 0.f, 0.f, 1.f};
			int m_zpos = -1;
			int m_lastMouseX = 0;
			int m_lastMouseY = 0;
			std::vector<WIHandle> m_children;
			mutable WIHandle m_parent = {};

			// Animation
			Vector2 m_translate {};  // static style offset ("translate")
			Vector2 m_flipOffset {}; // used by layout transitions
			size_t m_firstLayoutFrame = std::numeric_limits<size_t>::max();

			virtual void Render(const DrawInfo &drawInfo, DrawState &drawState, const Mat4 &matDraw, const Vector2 &scale = {1.f, 1.f}, uint32_t testStencilLevel = 0u, StencilPipeline stencilPipeline = StencilPipeline::Test);
			void UpdateChildOrder(WIBase *child = nullptr);
			void InitializeHandle();
			void UpdateMouseInBounds(bool forceFalse = false);
			void DoUpdateChildrenMouseInBounds(const Mat4 &parentPose, const Vector2 &cursorPos, bool ignoreVisibility, bool forceFalse);
			void UpdateChildrenMouseInBounds(bool ignoreVisibility = false, bool forceFalse = false);
			virtual void OnVisibilityChanged(bool bVisible);
			virtual void OnChildAdded(WIBase *child);
			virtual void OnChildRemoved(WIBase *child);
			virtual void OnRemove();

			bool ShouldThink() const;
		  protected:
			Vector2i m_pos {0, 0};
			Vector2i m_size {0, 0};
			Vector2i m_minSize {0, 0};
			std::optional<int32_t> m_maxWidth {};
			std::optional<int32_t> m_maxHeight {};
		  private:
			void UpdateThink();
			void UpdateMouseInBounds(const Vector2 &relPos, bool forceFalse);
			WIBase *FindDeepestChild(const std::function<bool(const WIBase &)> &predInspect, const std::function<bool(const WIBase &)> &predValidCandidate);
			util::PColorProperty m_color = nullptr;
			util::PBoolProperty m_bMouseInBounds = nullptr;
			util::PBoolProperty m_bVisible = nullptr;
			util::PBoolProperty m_bHasFocus = nullptr;
			util::PVector2Property m_scale = nullptr;
		  private:
			std::vector<util::GString> m_styleClasses;
			ElementStateFlags m_styledStatesMask = ElementStateFlags::None;
			WISkin *m_skin = nullptr;
			ChronoTimePoint m_clickStart;
			std::vector<util::GString>::iterator FindStyleClass(std::string_view className);
			std::vector<util::GString>::const_iterator FindStyleClass(std::string_view className) const;
			static bool __wiJoystickCallback(prosper::Window &window, const platform::Joystick &joystick, uint32_t key, platform::KeyState state);
			static bool __wiKeyCallback(prosper::Window &window, platform::Key key, int scanCode, platform::KeyState state, platform::Modifier mods);
			static bool __wiCharCallback(prosper::Window &window, unsigned int c);
			static bool __wiMouseButtonCallback(prosper::Window &window, platform::MouseButton button, platform::KeyState state, platform::Modifier mods);
			static bool __wiScrollCallback(prosper::Window &window, Vector2 offset);
			static bool __wiFileDragEnterCallback(prosper::Window &window);
			static bool __wiFileDragExitCallback(prosper::Window &window);
			static bool __wiFileDropCallback(prosper::Window &window, const std::vector<std::string> &files);

			static util::EventReply InjectMouseButtonCallback(WIBase &el, platform::MouseButton button, platform::KeyState state, platform::Modifier mods);
		};
		DLLWGUI std::ostream &operator<<(std::ostream &stream, WIBase &el);
	}
};

export {
	REGISTER_ENUM_FLAGS(pragma::gui::types::WIBase::StateFlags)
	REGISTER_ENUM_FLAGS(pragma::gui::DrawInfo::Flags)
	REGISTER_ENUM_FLAGS(pragma::gui::ElementStateFlags)
}