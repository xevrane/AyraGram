// AyraGram: everyone in a group call as floating photos.
#include "calls/group/calls_group_room.h"

#include "ayra/ui/ayra_tint.h"
#include "calls/group/calls_group_call.h"
#include "calls/group/calls_group_common.h"
#include "core/ui_integration.h"
#include "data/data_changes.h"
#include "data/data_group_call.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "ui/image/image_prepare.h"
#include "ui/painter.h"
#include "ui/power_saving.h"
#include "ui/text/text_options.h"

#include "styles/style_calls.h"
#include "styles/style_chat.h"

#include <cmath>

namespace Calls::Group {
namespace {

constexpr auto kSeats = 7;
constexpr auto kTickEach = crl::time(24);
constexpr auto kTickInactive = crl::time(60);
constexpr auto kTickMoving = crl::time(8);
constexpr auto kBackdropEach = crl::time(120);
constexpr auto kKeepCenterFor = crl::time(1200);
constexpr auto kLevelKeptFor = crl::time(260);
constexpr auto kBubbleShownFor = crl::time(6500);
constexpr auto kBubbleFade = crl::time(220);
constexpr auto kRefreshDelay = crl::time(60);

struct Seat {
	float64 x = 0.;
	float64 y = 0.;
};

[[nodiscard]] float64 S(float64 value) {
	return style::ConvertScaleExact(value);
}

[[nodiscard]] int I(int value) {
	return style::ConvertScale(value);
}

[[nodiscard]] std::vector<Seat> SeatsFor(int others, bool narrow) {
	if (narrow) {
		if (others <= 0) {
			return { { 0.5, 0.42 } };
		} else if (others <= 3) {
			auto result = std::vector<Seat>{ { 0.5, 0.28 } };
			for (auto i = 0; i != others; ++i) {
				result.push_back({ (i + 1.) / (others + 1.), 0.76 });
			}
			if (others == 3) {
				result[1].x = 0.18;
				result[3].x = 0.82;
			}
			return result;
		}
		auto result = std::vector<Seat>{ { 0.5, 0.18 } };
		const auto first = (others + 1) / 2;
		for (auto i = 0; i != others; ++i) {
			const auto top = (i < first);
			const auto count = top ? first : (others - first);
			const auto index = top ? i : (i - first);
			result.push_back({
				(count == 3) ? (0.18 + 0.32 * index) : (0.32 + 0.36 * index),
				top ? 0.543 : 0.833,
			});
		}
		return result;
	}
	switch (others) {
	case 0: return { { 0.5, 0.46 } };
	case 1: return { { 0.38, 0.46 }, { 0.7, 0.5 } };
	case 2: return { { 0.5, 0.46 }, { 0.2, 0.5 }, { 0.8, 0.5 } };
	case 3: return {
		{ 0.5, 0.46 },
		{ 0.19, 0.48 },
		{ 0.785, 0.24 },
		{ 0.82, 0.72 },
	};
	case 4: return {
		{ 0.5, 0.46 },
		{ 0.215, 0.22 },
		{ 0.785, 0.22 },
		{ 0.18, 0.7 },
		{ 0.82, 0.7 },
	};
	}
	auto result = std::vector<Seat>{
		{ 0.5, 0.43 },
		{ 0.215, 0.2 },
		{ 0.785, 0.2 },
		{ 0.145, 0.64 },
		{ 0.855, 0.64 },
		{ 0.315, 0.82 },
		{ 0.685, 0.82 },
	};
	result.resize(std::min(others + 1, kSeats));
	return result;
}

} // namespace

struct Room::Bubble {
	explicit Bubble(const Message &message) : message(message) {
	}

	Message message;
	Ui::Text::String text = { I(40) };
	crl::time shownAt = 0;
};

struct Room::Person {
	explicit Person(not_null<PeerData*> peer)
	: peer(peer)
	, seed((peer->id.value % 628) / 100.) {
	}

	const not_null<PeerData*> peer;
	const float64 seed = 0.;

	Ui::PeerUserpicView view;
	InMemoryKey photoKey;
	QImage photo;
	int photoSize = 0;

	QString name;
	QString status;
	QImage label;
	QString labelKey;

	bool me = false;
	bool speaking = false;
	bool micOff = false;
	bool hand = false;
	bool leaving = false;
	uint64 handRating = 0;

	int slot = -1; // Zero is the center.
	QPointF target;
	float64 targetRadius = 0.;
	QPointF now;
	float64 radius = 0.;
	float64 big = 0.;
	float64 shown = 0.;
	float64 glow = 0.;
	float64 level = 0.;
	float64 levelTo = 0.;
	crl::time levelAt = 0;
	crl::time lastSpoke = 0;
	bool moving = false;

	std::unique_ptr<Bubble> bubble;
	QRect painted;
};

Room::Room(QWidget *parent, not_null<GroupCall*> call)
: RpWidget(parent)
, _call(call)
, _backdrop(call->peer(), crl::guard(this, [=] {
	clearCaches();
	update();
}))
, _refreshTimer([=] { refresh(); })
, _bubbleTimer([=] { setMessages(base::take(_messages)); }) {
	setAttribute(Qt::WA_OpaquePaintEvent);
	setMouseTracking(true);

	_call->real(
	) | rpl::on_next([=](not_null<Data::GroupCall*> real) {
		subscribe(real);
	}, lifetime());

	_call->levelUpdates(
	) | rpl::on_next([=](const LevelUpdate &update) {
		if (update.me) {
			applyLevel(_call->joinAs(), update.value);
		} else if (_real) {
			if (const auto peer = _real->participantPeerByAudioSsrc(
					update.ssrc)) {
				applyLevel(peer, update.value);
			}
		}
	}, lifetime());

	rpl::merge(
		_call->mutedValue() | rpl::to_empty,
		_call->instanceStateValue() | rpl::to_empty,
		_call->joinAsValue() | rpl::to_empty
	) | rpl::on_next([=] {
		scheduleRefresh();
	}, lifetime());

	_call->peer()->session().downloaderTaskFinished(
	) | rpl::on_next([=] {
		for (const auto &person : _people) {
			if (person->peer->userpicUniqueKey(person->view)
				!= person->photoKey) {
				person->photo = QImage();
				update(outerRect(person.get()));
			}
		}
	}, lifetime());

	_call->peer()->session().changes().peerUpdates(
		Data::PeerUpdate::Flag::Photo | Data::PeerUpdate::Flag::Name
	) | rpl::on_next([=](const Data::PeerUpdate &update) {
		if (const auto person = find(update.peer)) {
			person->view = person->peer->createUserpicView();
			person->photo = QImage();
			person->peer->loadUserpic();
			scheduleRefresh();
		}
	}, lifetime());

	_live.init([=](crl::time now) {
		return tick(now);
	});
	PowerSaving::OnValue(
		PowerSaving::kCalls
	) | rpl::on_next([=](bool off) {
		if (off || anim::Disabled()) {
			_live.stop();
			_myLevel = 0.;
			arrange(true);
		} else {
			_live.start();
		}
	}, lifetime());

	refresh();
}

Room::~Room() = default;

QImage Room::Letters(not_null<PeerData*> peer, int size) {
	return Ayra::CallLetters(peer, size);
}

Ayra::CallLook Room::look() const {
	return Ayra::CallLookFor(false);
}

const QImage &Room::photo(int size) {
	return _backdrop.photo(size);
}

void Room::clearCaches() {
	for (const auto &person : _people) {
		person->label = QImage();
	}
}

void Room::subscribe(not_null<Data::GroupCall*> real) {
	_real = real;

	rpl::merge(
		real->participantsReloaded(),
		real->participantUpdated() | rpl::to_empty,
		real->scheduleDateValue() | rpl::to_empty
	) | rpl::on_next([=] {
		scheduleRefresh();
	}, lifetime());

	scheduleRefresh();
}

void Room::scheduleRefresh() {
	if (!_refreshTimer.isActive()) {
		_refreshTimer.callOnce(kRefreshDelay);
	}
}

Room::Person *Room::find(PeerData *peer) const {
	for (const auto &person : _people) {
		if (person->peer == peer && !person->leaving) {
			return person.get();
		}
	}
	return nullptr;
}

void Room::applyLevel(not_null<PeerData*> peer, float64 value) {
	if (const auto person = find(peer)) {
		person->levelTo = std::clamp(value * 1.25, 0., 1.);
		person->levelAt = crl::now();
	}
}

void Room::apply(
		not_null<Person*> person,
		const Data::GroupCallParticipant *participant) {
	const auto me = (person->peer == _call->joinAs());
	const auto was = std::tuple(
		person->name,
		person->status,
		person->micOff,
		person->hand);
	person->me = me;
	person->name = me
		? tr::lng_from_you(tr::now)
		: person->peer->shortName();
	if (me) {
		const auto muted = _call->muted();
		person->hand = (muted == MuteState::RaisedHand);
		person->micOff = (muted != MuteState::Active)
			&& (muted != MuteState::PushToTalk);
		person->speaking = !person->micOff
			&& participant
			&& (participant->speaking || participant->additionalSpeaking);
		const auto state = _call->instanceState();
		person->status = person->speaking
			? tr::lng_group_call_active(tr::now)
			: (state == GroupCall::InstanceState::Disconnected)
			? tr::lng_group_call_connecting(tr::now)
			: person->hand
			? tr::lng_group_call_raised_hand_status(tr::now)
			: (muted == MuteState::ForceMuted)
			? tr::lng_group_call_force_muted(tr::now)
			: tr::lng_group_call_inactive(tr::now);
	} else if (participant) {
		person->handRating = participant->raisedHandRating;
		person->hand = participant->muted
			&& !participant->canSelfUnmute
			&& participant->raisedHandRating;
		person->micOff = participant->muted;
		person->speaking = !participant->mutedByMe
			&& (participant->speaking || participant->additionalSpeaking);
		person->status = participant->mutedByMe
			? tr::lng_group_call_muted_by_me_status(tr::now)
			: person->speaking
			? tr::lng_group_call_active(tr::now)
			: person->hand
			? tr::lng_group_call_raised_hand_status(tr::now)
			: tr::lng_group_call_inactive(tr::now);
	}
	if (person->speaking) {
		person->lastSpoke = crl::now();
	}
	if (was != std::tuple(
			person->name,
			person->status,
			person->micOff,
			person->hand)) {
		update(outerRect(person));
	}
}

void Room::refresh() {
	_refreshTimer.cancel();

	const auto now = crl::now();
	const auto scheduled = (_call->scheduleDate() != 0);
	const auto me = _call->joinAs();

	struct Candidate {
		PeerData *peer = nullptr;
		const Data::GroupCallParticipant *participant = nullptr;
		int64 rank = 0;
	};
	auto candidates = std::vector<Candidate>();
	const auto hasBubble = [&](PeerData *peer) {
		return ranges::any_of(_messages, [&](const Message &message) {
			const auto i = _messageSeen.find(message.id);
			return (message.peer == peer)
				&& (i != end(_messageSeen))
				&& (now - i->second < kBubbleShownFor);
		});
	};
	const auto add = [&](
			not_null<PeerData*> peer,
			const Data::GroupCallParticipant *participant) {
		auto rank = int64(0);
		if (participant) {
			const auto speaking = !participant->mutedByMe
				&& (participant->speaking || participant->additionalSpeaking);
			rank = participant->lastActive
				? participant->lastActive
				: (participant->date / 2);
			if (!participant->muted) {
				rank += int64(1) << 34;
			}
			if (participant->raisedHandRating) {
				rank += int64(1) << 36;
			}
			if (speaking) {
				rank += int64(1) << 38;
			}
		}
		if (hasBubble(peer)) {
			rank += int64(1) << 37;
		}
		if (peer == me) {
			rank += int64(1) << 40;
		} else if (find(peer)) {
			// Don't let people jump in and out without a reason.
			rank += int64(1) << 35;
		}
		candidates.push_back({ peer, participant, rank });
	};
	auto meFound = false;
	if (!scheduled) {
		if (_real) {
			for (const auto &participant : _real->participants()) {
				if (participant.peer == me) {
					meFound = true;
				}
				add(participant.peer, &participant);
			}
		}
		if (!meFound) {
			add(me, nullptr);
		}
	}
	const auto count = std::min(int(candidates.size()), kSeats);
	ranges::partial_sort(
		candidates,
		begin(candidates) + count,
		ranges::greater(),
		&Candidate::rank);
	candidates.resize(count);

	auto changed = false;
	for (const auto &person : _people) {
		const auto stays = ranges::contains(
			candidates,
			person->peer.get(),
			&Candidate::peer);
		if (!stays && !person->leaving) {
			person->leaving = true;
			person->slot = -1;
			person->bubble = nullptr;
			changed = true;
		}
	}
	for (const auto &candidate : candidates) {
		auto person = find(candidate.peer);
		if (!person) {
			_people.push_back(std::make_unique<Person>(candidate.peer));
			person = _people.back().get();
			person->view = person->peer->createUserpicView();
			person->peer->loadUserpic();
			changed = true;
		}
		apply(person, candidate.participant);
	}
	refreshSpeaking();
	if (changed || !_started) {
		arrange();
	}
}

void Room::refreshSpeaking() {
	// Who is in the center: the one who speaks, others only after a pause.
	const auto now = crl::now();
	const auto center = find(_center);
	if (center && center->speaking) {
		_centerSpoke = now;
		return;
	}
	auto best = (Person*)nullptr;
	for (const auto &person : _people) {
		if (person->leaving) {
			continue;
		} else if (person->speaking
			&& (!best || !best->speaking || (best->level < person->level))) {
			best = person.get();
		} else if (!best && !center && !person->me) {
			best = person.get();
		}
	}
	if (!best && !center && !_people.empty()) {
		for (const auto &person : _people) {
			if (!person->leaving) {
				best = person.get();
				break;
			}
		}
	}
	if (!best || best == center) {
		return;
	} else if (center && now - _centerSpoke < kKeepCenterFor) {
		_refreshTimer.callOnce(kKeepCenterFor);
		return;
	}
	if (center) {
		std::swap(center->slot, best->slot);
	}
	_center = best->peer;
	_centerSpoke = now;
	arrange();
}

void Room::arrange(bool instant) {
	auto used = std::vector<not_null<Person*>>();
	for (const auto &person : _people) {
		if (!person->leaving) {
			used.push_back(person.get());
		}
	}
	ranges::stable_sort(used, ranges::less(), [&](not_null<Person*> person) {
		return (person->peer == _center)
			? -1
			: (person->slot < 0)
			? 1000
			: person->slot;
	});
	const auto w = float64(_area.width());
	const auto h = float64(_area.height());
	const auto narrow = (w < S(620)) || (w < h * 1.15);
	_scale = narrow
		? std::clamp(
			std::min(w / S(380), h / S((used.size() > 1) ? 420. : 330.)),
			0.55,
			1.7)
		: std::clamp(std::min(w / S(1000), h / S(454)), 0.6, 1.8);
	if (!narrow && w < S(1000)) {
		_scale = std::clamp(
			std::min(0.42 + 0.58 * w / S(1000), h / S(454)),
			0.6,
			1.);
	}
	const auto seats = SeatsFor(int(used.size()) - 1, narrow);
	auto slot = 0;
	for (const auto &person : used) {
		person->slot = slot;
		const auto &seat = seats[slot];
		person->target = QPointF(
			_area.x() + w * seat.x,
			_area.y() + h * seat.y);
		person->targetRadius = _scale * (narrow
			? ((used.size() > 4) ? S(slot ? 32. : 50.) : S(slot ? 42. : 72.))
			: S(slot ? 42. : 92.));
		if (person->shown == 0. || instant || !_live.animating()) {
			person->now = person->target;
			person->radius = person->targetRadius;
			person->big = slot ? 0. : 1.;
		}
		if (instant || !_live.animating()) {
			person->shown = 1.;
			person->glow = person->speaking ? 1. : 0.;
		}
		person->moving = true;
		++slot;
	}
	if (instant || !_live.animating()) {
		_people.erase(
			ranges::remove_if(_people, [](const auto &person) {
				return person->leaving;
			}),
			end(_people));
		_pressed = nullptr;
	}
	_started = true;
	update();
}

bool Room::step(not_null<Person*> person, float64 passed) {
	const auto towards = [&](float64 &value, float64 to, float64 time) {
		const auto delta = to - value;
		if (std::abs(delta) < 0.002) {
			value = to;
			return false;
		}
		value += delta * (1. - std::exp(-passed / time));
		return true;
	};
	auto moving = false;
	auto x = person->now.x();
	auto y = person->now.y();
	const auto away = [&] {
		const auto dx = person->target.x() - x;
		const auto dy = person->target.y() - y;
		return (dx * dx + dy * dy) > 0.05;
	}();
	if (away) {
		towards(x, person->target.x(), 150.);
		towards(y, person->target.y(), 150.);
		person->now = QPointF(x, y);
		moving = true;
	} else {
		person->now = person->target;
	}
	if (std::abs(person->targetRadius - person->radius) > 0.1) {
		towards(person->radius, person->targetRadius, 150.);
		moving = true;
	} else {
		person->radius = person->targetRadius;
	}
	towards(person->big, person->slot ? 0. : 1., 130.);
	if (towards(person->shown, person->leaving ? 0. : 1., 90.)) {
		moving = true;
	}
	if (towards(person->glow, person->speaking ? 1. : 0., 140.)) {
		moving = true;
	}
	const auto now = crl::now();
	const auto level = (now - person->levelAt < kLevelKeptFor)
		? person->levelTo
		: 0.;
	towards(person->level, level, (level > person->level) ? 60. : 180.);
	return moving;
}

bool Room::tick(crl::time now) {
	if (!isVisible() || window()->isMinimized() || _area.isEmpty()) {
		_lastTick = now;
		return true;
	}
	const auto moving = ranges::any_of(_people, &Person::moving);
	const auto each = moving
		? kTickMoving
		: window()->isActiveWindow()
		? kTickEach
		: kTickInactive;
	const auto passed = now - _lastTick;
	if (passed < each) {
		return true;
	}
	_lastTick = now;
	const auto use = float64(std::min(passed, crl::time(100)));
	_seconds += use / 1000.;

	auto removed = false;
	for (const auto &person : _people) {
		const auto was = person->painted;
		person->moving = step(person.get(), use);
		if (person->leaving && person->shown == 0.) {
			removed = true;
		}
		if (person->bubble
			&& now - person->bubble->shownAt < kBubbleFade * 2) {
			person->moving = true;
		}
		if (_peopleShown && !_video) {
			update(was.united(outerRect(person.get())));
		}
		if (person->me) {
			_myLevel = person->level;
		}
	}
	if (removed) {
		_pressed = nullptr;
		_people.erase(
			ranges::remove_if(_people, [](const auto &person) {
				return person->leaving && person->shown == 0.;
			}),
			end(_people));
	}
	if (_video) {
		for (const auto &tile : _tiles) {
			update(tile.x(), tile.y() - I(40), tile.width(), I(48));
		}
	} else if (now - _lastBackdrop >= kBackdropEach
		&& window()->isActiveWindow()) {
		_lastBackdrop = now;
		_backdrop.advance(now);
		update();
	}
	_ticks.fire({});
	return true;
}

void Room::setArea(QRect area) {
	if (_area == area) {
		return;
	}
	const auto first = _area.isEmpty();
	const auto resized = (_area.size() != area.size());
	_area = area;
	arrange(first || (resized && !_live.animating()));
}

void Room::setHint(const QString &hint) {
	if (_hint != hint) {
		_hint = hint;
		update();
	}
}

void Room::setPeopleShown(bool shown) {
	if (_peopleShown != shown) {
		_peopleShown = shown;
		update();
	}
}

void Room::setVideo(bool video) {
	if (_video != video) {
		_video = video;
		setCursor(style::cur_default);
		update();
	}
}

void Room::setSpeakingTiles(std::vector<QRect> tiles) {
	if (_tiles != tiles) {
		_tiles = std::move(tiles);
		update();
	}
}

void Room::setMessages(std::vector<Message> list) {
	const auto now = crl::now();
	auto seen = base::flat_map<MsgId, crl::time>();
	for (const auto &message : list) {
		const auto i = _messageSeen.find(message.id);
		seen.emplace(
			message.id,
			(i != end(_messageSeen)) ? i->second : now);
	}
	_messages = std::move(list);

	// A sent message gets another id, don't show it as a new one.
	for (const auto &message : _messages) {
		const auto person = find(message.peer);
		const auto bubble = person ? person->bubble.get() : nullptr;
		if (bubble
			&& message.mine
			&& bubble->message.id != message.id
			&& !seen.contains(bubble->message.id)
			&& bubble->message.text == message.text) {
			seen[message.id] = bubble->shownAt;
			bubble->message = message;
		}
	}
	_messageSeen = std::move(seen);

	refresh();

	auto next = crl::time(0);
	for (const auto &person : _people) {
		auto latest = (const Message*)nullptr;
		for (const auto &message : _messages) {
			if (message.peer == person->peer
				&& !message.text.empty()
				&& (now - _messageSeen[message.id] < kBubbleShownFor)) {
				latest = &message;
			}
		}
		if (!latest || person->leaving) {
			if (person->bubble) {
				update(bubbleRect(person.get()).marginsAdded(
					{ I(12), I(12), I(12), I(20) }));
				person->bubble = nullptr;
			}
			continue;
		}
		const auto till = _messageSeen[latest->id] + kBubbleShownFor - now;
		next = next ? std::min(next, till) : till;
		if (person->bubble && person->bubble->message.id == latest->id) {
			if (person->bubble->message.failed != latest->failed) {
				person->bubble->message = *latest;
				update();
			}
			continue;
		}
		auto bubble = std::make_unique<Bubble>(*latest);
		bubble->shownAt = _messageSeen[latest->id];
		bubble->text.setMarkedText(
			st::defaultTextStyle,
			latest->text,
			kMarkupTextOptions,
			Core::TextContext({
				.session = &_call->peer()->session(),
				.repaint = crl::guard(this, [=] { update(); }),
			}));
		person->bubble = std::move(bubble);
		person->moving = true;
		update(outerRect(person.get()));
	}
	if (next) {
		_bubbleTimer.callOnce(std::max(next, crl::time(1)));
	} else {
		_bubbleTimer.cancel();
	}
}

QPointF Room::position(not_null<const Person*> person) const {
	return person->now + QPointF(
		S(4.) * std::sin(_seconds * 0.62 + person->seed),
		S(5.) * std::sin(_seconds * 0.83 + person->seed * 1.7));
}

QRect Room::bubbleRect(not_null<const Person*> person) const {
	const auto bubble = person->bubble.get();
	if (!bubble) {
		return QRect();
	}
	const auto max = std::min(I(230), std::max(width() - I(60), I(80)));
	const auto inner = std::min(bubble->text.maxWidth(), max);
	const auto line = st::defaultTextStyle.font->height;
	const auto text = std::min(bubble->text.countHeight(inner), line * 3);
	const auto full = QSize(inner + 2 * I(14), text + 2 * I(9));
	const auto center = position(person);
	const auto bottom = center.y() - person->radius * 1.36;
	const auto x = std::clamp(
		int(base::SafeRound(center.x() - full.width() / 2.)),
		I(12),
		std::max(width() - full.width() - I(12), I(12)));
	const auto y = std::max(
		int(base::SafeRound(bottom)) - full.height(),
		_area.y() - I(8));
	return QRect(QPoint(x, y), full);
}

QRect Room::outerRect(not_null<const Person*> person) const {
	const auto center = position(person);
	const auto r = person->radius * ((person->glow > 0.) ? 2.25 : 1.75)
		+ S(4.);
	const auto side = std::max(r, S(110.));
	auto result = QRectF(
		center.x() - side,
		center.y() - r,
		side * 2,
		r + std::max(r, person->radius * 1.1 + S(70.))).toAlignedRect();
	if (person->bubble) {
		result = result.united(bubbleRect(person).marginsAdded(
			{ I(12), I(12), I(12), I(20) }));
	}
	return result;
}

void Room::validatePhoto(not_null<Person*> person, int size) {
	const auto key = person->peer->userpicUniqueKey(person->view);
	if (!person->photo.isNull()
		&& person->photoKey == key
		&& (person->photoSize == size
			|| (person->moving && person->photoSize > size))) {
		return;
	}
	const auto ratio = style::DevicePixelRatio();
	person->photoKey = key;
	person->photoSize = size;
	person->photo = person->peer->hasUserpic()
		? PeerData::GenerateUserpicImage(
			person->peer,
			person->view,
			size * ratio,
			size * ratio / 2)
		: Letters(person->peer, size);
	person->photo.setDevicePixelRatio(ratio);
}

void Room::paintLabel(
		QPainter &p,
		not_null<Person*> person,
		QPointF center) {
	const auto big = (person->big > 0.5);
	const auto opacity = std::min(std::abs(person->big - 0.5) * 2.5, 1.);
	const auto colors = look();
	const auto wide = I(big ? 260 : 150);
	const auto key = person->name
		+ '\n'
		+ person->status
		+ '\n'
		+ (big ? '1' : '0')
		+ (colors.light ? '1' : '0');
	if (person->label.isNull() || person->labelKey != key) {
		const auto name = style::font(
			I(big ? 24 : 14),
			style::FontFlag::Bold,
			0);
		const auto status = style::font(I(big ? 14 : 13), 0, 0);
		const auto size = QSize(
			wide,
			name->height + status->height + I(2));
		const auto ratio = style::DevicePixelRatio();
		person->labelKey = key;
		person->label = QImage(
			size * ratio,
			QImage::Format_ARGB32_Premultiplied);
		person->label.setDevicePixelRatio(ratio);
		person->label.fill(Qt::transparent);
		auto q = QPainter(&person->label);
		q.setPen(colors.text);
		q.setFont(name);
		q.drawText(
			QRect(0, 0, wide, name->height),
			name->elided(person->name, wide),
			style::al_top);
		q.setPen(person->speaking && !big ? colors.accent : colors.sub);
		q.setFont(status);
		q.drawText(
			QRect(0, name->height, wide, status->height + I(2)),
			status->elided(person->status, wide),
			style::al_top);
	}
	p.setOpacity(p.opacity() * opacity);
	p.drawImage(
		QPointF(
			center.x() - wide / 2.,
			center.y() + person->radius * 1.1 + S(4.)),
		person->label);
}

void Room::paintBadge(
		QPainter &p,
		not_null<Person*> person,
		QPointF center) {
	if (!person->micOff && !person->hand) {
		return;
	}
	const auto colors = look();
	const auto r = person->radius;
	const auto size = S(13.) * std::clamp(r / S(42.), 0.8, 1.4);
	const auto at = center + QPointF(r * 0.76, r * 0.76);
	p.setPen(Qt::NoPen);
	p.setBrush(person->hand
		? colors.accent
		: colors.light
		? QColor(255, 255, 255)
		: Ayra::Themed(QColor(58, 46, 92)));
	p.drawEllipse(at, size, size);
	Ayra::PaintCallIcon(
		p,
		person->hand ? Ayra::CallIcon::Hand : Ayra::CallIcon::MicrophoneOff,
		at,
		int(size * 1.25),
		person->hand ? colors.onAccent : colors.text);
}

void Room::paintPerson(QPainter &p, not_null<Person*> person) {
	if (person->shown <= 0.) {
		return;
	}
	const auto center = position(person);
	const auto shown = person->shown;
	p.save();
	p.setOpacity(shown);
	if (shown < 1.) {
		const auto scale = 0.7 + 0.3 * shown;
		p.translate(center);
		p.scale(scale, scale);
		p.translate(-center);
	}
	auto hq = PainterHighQualityEnabler(p);
	Ayra::PaintCallPerson(
		p,
		center,
		person->radius,
		_seconds + person->seed,
		person->level,
		person->glow,
		look());
	const auto size = std::max(int(base::SafeRound(person->radius * 2)), 2);
	validatePhoto(person, size);
	p.drawImage(
		QRectF(
			center.x() - person->radius,
			center.y() - person->radius,
			person->radius * 2,
			person->radius * 2),
		person->photo);
	paintBadge(p, person, center);
	paintLabel(p, person, center);
	p.restore();
}

void Room::paintBubble(QPainter &p, not_null<Person*> person) {
	const auto bubble = person->bubble.get();
	if (!bubble) {
		return;
	}
	const auto now = crl::now();
	const auto passed = now - bubble->shownAt;
	const auto left = kBubbleShownFor - passed;
	const auto shown = _live.animating()
		? std::clamp(
			std::min(passed, left) / float64(kBubbleFade),
			0.,
			1.)
		: 1.;
	const auto rect = bubbleRect(person);
	const auto center = position(person);
	const auto radius = S(16.);
	auto hq = PainterHighQualityEnabler(p);
	p.save();
	p.setOpacity(shown * person->shown);
	const auto grow = 0.85 + 0.15 * shown;
	const auto from = QPointF(center.x(), rect.y() + rect.height());
	p.translate(from);
	p.scale(grow, grow);
	p.translate(-from);

	p.setPen(Qt::NoPen);
	p.setBrush(QColor(30, 16, 70, 26));
	p.drawRoundedRect(
		QRectF(rect).translated(0, S(3.)).marginsAdded(
			{ S(2.), S(1.), S(2.), S(2.) }),
		radius + S(2.),
		radius + S(2.));
	auto path = QPainterPath();
	path.addRoundedRect(QRectF(rect), radius, radius);
	const auto tail = std::clamp(
		center.x(),
		rect.x() + radius + S(8.),
		std::max(
			rect.x() + rect.width() - radius - S(8.),
			rect.x() + radius + S(8.)));
	const auto bottom = float64(rect.y() + rect.height());
	auto triangle = QPainterPath();
	triangle.moveTo(tail - S(7.), bottom - S(1.));
	triangle.lineTo(tail, bottom + S(7.));
	triangle.lineTo(tail + S(7.), bottom - S(1.));
	triangle.closeSubpath();
	p.setBrush(QColor(255, 255, 255));
	p.drawPath(path.united(triangle));

	p.setPen(bubble->message.failed
		? QColor(217, 52, 63)
		: QColor(28, 20, 48));
	bubble->text.draw(p, {
		.position = rect.topLeft() + QPoint(I(14), I(9)),
		.availableWidth = rect.width() - 2 * I(14),
		.palette = &st::defaultTextPalette,
		.spoiler = Ui::Text::DefaultSpoilerCache(),
		.now = now,
		.elisionLines = 3,
	});
	p.restore();
}

void Room::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	if (_video) {
		p.fillRect(e->rect(), Ayra::CallVideoBackground());
		const auto colors = look();
		for (const auto &tile : _tiles) {
			auto level = 0.;
			for (const auto &person : _people) {
				if (person->speaking) {
					level = std::max(level, person->level);
				}
			}
			Ayra::PaintCallEars(p, QRectF(tile), level, colors);
		}
		return;
	}
	_backdrop.paint(p, size(), e->region());
	if (!_hint.isEmpty()) {
		p.setPen(look().text);
		p.setFont(st::normalFont);
		p.drawText(
			QRect(_area.x(), _area.y() - I(4), _area.width(), I(22)),
			_hint,
			style::al_center);
	}
	if (!_peopleShown || _area.isEmpty()) {
		return;
	}
	const auto clip = e->rect();
	for (const auto pass : { 0, 1 }) {
		for (const auto &person : _people) {
			const auto center = !person->slot;
			if (center == (pass == 0)) {
				person->painted = outerRect(person.get());
				if (person->painted.intersects(clip)) {
					paintPerson(p, person.get());
				}
			}
		}
	}
	for (const auto &person : _people) {
		paintBubble(p, person.get());
	}
}

Room::Person *Room::personAt(QPoint point) const {
	if (!_peopleShown || _video) {
		return nullptr;
	}
	auto result = (Person*)nullptr;
	for (const auto &person : _people) {
		const auto delta = QPointF(point) - position(person.get());
		const auto r = person->radius * 1.15;
		if (!person->leaving
			&& QPointF::dotProduct(delta, delta) <= r * r
			&& (!result || person->slot)) {
			result = person.get();
		}
	}
	return result;
}

Room::Person *Room::bubbleAt(QPoint point) const {
	if (!_peopleShown || _video) {
		return nullptr;
	}
	for (const auto &person : _people) {
		if (person->bubble && bubbleRect(person.get()).contains(point)) {
			return person.get();
		}
	}
	return nullptr;
}

void Room::mouseMoveEvent(QMouseEvent *e) {
	setCursor((bubbleAt(e->pos()) || personAt(e->pos()))
		? style::cur_pointer
		: style::cur_default);
}

void Room::mousePressEvent(QMouseEvent *e) {
	const auto bubble = bubbleAt(e->pos());
	_pressedBubble = (bubble != nullptr);
	_pressed = bubble ? bubble : personAt(e->pos());
}

void Room::mouseReleaseEvent(QMouseEvent *e) {
	const auto pressed = base::take(_pressed);
	if (!pressed) {
		return;
	} else if (_pressedBubble) {
		if (bubbleAt(e->pos()) == pressed) {
			_messageMenus.fire({
				pressed->bubble->message,
				e->globalPos(),
			});
		}
	} else if (personAt(e->pos()) == pressed) {
		_clicks.fire_copy(pressed->peer);
	}
}

void Room::leaveEventHook(QEvent *e) {
	setCursor(style::cur_default);
	RpWidget::leaveEventHook(e);
}

} // namespace Calls::Group
