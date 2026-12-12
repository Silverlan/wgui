// SPDX-FileCopyrightText: (c) 2026 Silverlan <opensource@pragma-engine.com>
// SPDX-License-Identifier: MIT

export module pragma.gui:animator;

import :handle;
import :types.base;

export namespace pragma::gui {
	// Animatable GUI properties
	enum class AnimProperty : uint8_t {
		Color,           // Vector3
		Alpha,           // float
		BackgroundColor, // Vector4
		BorderColor,     // Vector4
		CornerRadii,     // Vector4
		OutlineColor,    // Vector4
		Translate,       // Vector2
		Position,        // float

		// Not set via style
		FlipOffset, // Vector2

		Count,
	};
	struct Transition {
		float duration = 0.f;
		float delay = 0.f;
		math::EaseMode easingMode = math::EaseMode::Out;
		math::EaseType easing = math::EaseType::Cubic;
	};
	using TransitionSet = std::array<std::optional<Transition>, static_cast<size_t>(AnimProperty::Count)>;
	using AnimValue = std::variant<float, Vector2, Vector3, Vector4>;

	class Animator {
	  public:
		void SetEnabled(bool enabled);
		bool IsEnabled() const { return m_enabled; }

		void SetTransitions(const types::WIBase &owner, const TransitionSet &set) { m_transitions[&owner] = set; }
		const Transition *GetTransition(const types::WIBase &owner, AnimProperty prop) const;

		// owner = styled element, target = element that is actually modified (e.g. owner itself, or skin_background, etc.)
		void SetStyleValue(const types::WIBase &owner, types::WIBase &target, AnimProperty prop, const AnimValue &value);
		void Animate(types::WIBase &target, AnimProperty prop, const AnimValue &from, const AnimValue &to, const Transition &tr, std::function<void()> onDone = {});
		void OnLayoutPosChanged(types::WIBase &el, const Vector2i &oldPos, const Vector2i &newPos);
		void MarkStyleChange();

		void Update(double dt);
		void Cancel(types::WIBase &el);
		void CancelAll();
	  private:
		struct Key {
			types::WIBase *el;
			AnimProperty prop;
			bool operator==(const Key &) const = default;
		};
		struct KeyHash {
			size_t operator()(const Key &k) const
			{
				util::Hash hash = 0;
				hash = util::hash_combine<const void *>(hash, k.el);
				hash = util::hash_combine<AnimProperty>(hash, k.prop);
				return hash;
			}
		};
		struct Tween {
			AnimValue from, to, current;
			Transition tr;
			float elapsed = 0.f;
			std::function<void()> onDone;
		};
		struct PropState {
			std::optional<AnimValue> target;
			std::optional<Tween> tween;
		};
		PropState &GetPropState(types::WIBase &el, AnimProperty prop) { return m_props[Key {&el, prop}]; }
		PropState *FindActive(const Key &key)
		{
			auto it = m_props.find(key);
			return (it != m_props.end() && it->second.tween) ? &it->second : nullptr;
		}

		bool m_enabled = true;
		std::optional<size_t> m_styleChangeFrame {};
		std::unordered_map<Key, PropState, KeyHash> m_props;
		std::unordered_map<const types::WIBase *, TransitionSet> m_transitions;
		std::vector<Key> m_active;
	};
}
