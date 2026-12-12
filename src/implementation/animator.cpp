// SPDX-FileCopyrightText: (c) 2026 Silverlan <opensource@pragma-engine.com>
// SPDX-License-Identifier: MIT

module pragma.gui;

import :animator;

static void apply_value(pragma::gui::types::WIBase &el, pragma::gui::AnimProperty prop, const pragma::gui::AnimValue &v)
{
	switch(prop) {
	case pragma::gui::AnimProperty::Color:
		{
			auto c = glm::clamp(std::get<Vector3>(v), Vector3 {0.f}, Vector3 {1.f});
			el.SetColor(c.x, c.y, c.z, el.GetAlpha());
			break;
		}
	case pragma::gui::AnimProperty::Alpha:
		el.SetAlpha(std::clamp(std::get<float>(v), 0.f, 1.f));
		break;
	case pragma::gui::AnimProperty::BackgroundColor:
	case pragma::gui::AnimProperty::OutlineColor:
		el.SetColor(std::get<Vector4>(v));
		break;
	case pragma::gui::AnimProperty::BorderColor:
		if(auto *r = dynamic_cast<pragma::gui::types::StyledRect *>(&el)) {
			auto &c = std::get<Vector4>(v);
			r->SetBorderColor(Color {c});
		}
		break;
	case pragma::gui::AnimProperty::CornerRadii:
		if(auto *r = dynamic_cast<pragma::gui::types::StyledRect *>(&el))
			r->SetCornerRadii(std::get<Vector4>(v));
		break;
	case pragma::gui::AnimProperty::FlipOffset:
		el.SetFlipOffset(std::get<Vector2>(v));
		break;
	case pragma::gui::AnimProperty::Translate:
		el.SetTranslate(std::get<Vector2>(v));
		break;
	default:
		break;
	}
}

static pragma::gui::AnimValue mix(const pragma::gui::AnimValue &a, const pragma::gui::AnimValue &b, float t, pragma::gui::AnimProperty prop)
{
	switch(prop) {
	case pragma::gui::AnimProperty::Color:
		return pragma::math::lerp_rgb(std::get<Vector3>(a), std::get<Vector3>(b), t);
	case pragma::gui::AnimProperty::BackgroundColor:
	case pragma::gui::AnimProperty::BorderColor:
	case pragma::gui::AnimProperty::OutlineColor:
		{
			auto c0 = std::get<Vector4>(a);
			auto c1 = std::get<Vector4>(b);
			return Vector4 {pragma::math::lerp_rgb(Vector3 {c0.x, c0.y, c0.z}, Vector3 {c1.x, c1.y, c1.z}, t), pragma::math::lerp(c0.w, c1.w, t)};
		}
	default:
		break;
	}
	return std::visit([&](auto &&x) -> pragma::gui::AnimValue { return x + (std::get<std::decay_t<decltype(x)>>(b) - x) * t; }, a);
}

const pragma::gui::Transition *pragma::gui::Animator::GetTransition(const types::WIBase &owner, AnimProperty prop) const
{
	auto it = m_transitions.find(&owner);
	if(it == m_transitions.end())
		return nullptr;
	auto &t = it->second[static_cast<size_t>(prop)];
	return (t && t->duration > 0.f) ? &*t : nullptr;
}

void pragma::gui::Animator::SetStyleValue(const types::WIBase &owner, types::WIBase &target, AnimProperty prop, const AnimValue &value)
{
	auto &ps = GetPropState(target, prop);
	auto *tr = GetTransition(owner, prop);
	if(!m_enabled || !tr || !ps.target || !target.IsVisible()) {
		// Snap to value
		ps.tween.reset();
		ps.target = value;
		apply_value(target, prop, value);
		return;
	}
	if(*ps.target == value)
		return;
	auto from = ps.tween ? ps.tween->current : *ps.target;
	Animate(target, prop, from, value, *tr);
}

void pragma::gui::Animator::Animate(types::WIBase &target, AnimProperty prop, const AnimValue &from, const AnimValue &to, const Transition &tr, std::function<void()> onDone)
{
	Key key {&target, prop};
	auto &ps = m_props[key];
	auto wasActive = ps.tween.has_value();
	ps.target = to;
	ps.tween = Tween {from, to, from, tr, 0.f, std::move(onDone)};
	apply_value(target, prop, from);
	if(!wasActive)
		m_active.push_back(key);
}

void pragma::gui::Animator::Update(double dt)
{
	if(m_active.empty())
		return;
	dt = std::min(dt, 1.0 / 15.0); // clamp to ~67ms
	std::vector<std::function<void()>> completed;
	for(size_t i = 0; i < m_active.size();) {
		auto key = m_active[i]; // copy, since loop can modify m_active
		auto *ps = FindActive(key);
		if(!ps) {
			m_active[i] = m_active.back();
			m_active.pop_back();
			continue;
		}
		auto &tw = *ps->tween;
		tw.elapsed += static_cast<float>(dt);

		auto t = std::clamp((tw.elapsed - tw.tr.delay) / tw.tr.duration, 0.f, 1.f);
		tw.current = mix(tw.from, tw.to, (t >= 1.f) ? 1.f : math::ease(t, tw.tr.easing, tw.tr.easingMode), key.prop);
		auto value = tw.current;
		auto finished = (t >= 1.f);
		if(finished) {
			if(tw.onDone)
				completed.push_back(std::move(tw.onDone));
			ps->tween.reset();
		}
		apply_value(*key.el, key.prop, value);
		if(finished) {
			m_active[i] = m_active.back();
			m_active.pop_back();
		}
		else
			++i;
	}
	for(auto &f : completed)
		f(); // user callbacks
}

void pragma::gui::Animator::OnLayoutPosChanged(types::WIBase &el, const Vector2i &oldPos, const Vector2i &newPos)
{
	auto *tr = GetTransition(el, AnimProperty::Position);
	if(!m_enabled || !tr || !el.IsVisible() || !el.HasSettledLayout())
		return;
	if(!m_styleChangeFrame || WGUI::GetInstance().GetLastThinkIndex() > *m_styleChangeFrame + 1)
		return;
	auto from = el.GetFlipOffset() + Vector2 {oldPos.x - newPos.x, oldPos.y - newPos.y};
	Animate(el, AnimProperty::FlipOffset, from, Vector2 {0.f, 0.f}, *tr);
}
void pragma::gui::Animator::MarkStyleChange() { m_styleChangeFrame = WGUI::GetInstance().GetLastThinkIndex(); }

void pragma::gui::Animator::Cancel(types::WIBase &el)
{
	for(size_t i = 0; i < static_cast<size_t>(AnimProperty::Count); ++i)
		m_props.erase(Key {&el, static_cast<AnimProperty>(i)});
	m_transitions.erase(&el);
}
void pragma::gui::Animator::CancelAll()
{
	m_props.clear();
	m_active.clear();
}
void pragma::gui::Animator::SetEnabled(bool enabled)
{
	m_enabled = enabled;
	if(!enabled)
		CancelAll();
}
