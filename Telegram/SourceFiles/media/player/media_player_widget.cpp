/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "media/player/media_player_widget.h"

#include "core/application.h"
#include "core/core_settings.h"
#include "data/data_document.h"
#include "data/data_session.h"
#include "history/history_item.h"
#include "lang/lang_keys.h"
#include "media/audio/media_audio.h"
#include "media/player/media_player_instance.h"
#include "media/view/media_view_playback_progress.h"
#include "ui/widgets/shadow.h"
#include "styles/style_basic.h"
#include "styles/style_widgets.h"

#include <QtGui/QWheelEvent>

namespace Media::Player {
namespace {

using Ayra::PlayerIcon;

constexpr auto kHeight = 56;

[[nodiscard]] int S(int value) {
	return style::ConvertScale(value);
}

} // namespace

Widget::Widget(
	QWidget *parent,
	not_null<Ui::RpWidget*> cardParent,
	not_null<Window::SessionController*> controller)
: RpWidget(parent)
, _controller(controller)
, _cardParent(cardParent)
, _previous(Ui::CreateChild<Ayra::PlayerButton>(
	this,
	PlayerIcon::Previous,
	S(34),
	false))
, _play(Ui::CreateChild<Ayra::PlayerButton>(
	this,
	PlayerIcon::Play,
	S(38),
	true))
, _next(Ui::CreateChild<Ayra::PlayerButton>(
	this,
	PlayerIcon::Next,
	S(34),
	false))
, _name(Ui::CreateChild<Ayra::PlayerName>(this, false))
, _wave(Ui::CreateChild<Ayra::PlayerWave>(this))
, _speed(Ui::CreateChild<Ayra::PlayerSpeed>(this))
, _queue(Ui::CreateChild<Ayra::PlayerButton>(
	this,
	PlayerIcon::Queue,
	S(34),
	false))
, _close(Ui::CreateChild<Ayra::PlayerButton>(
	this,
	PlayerIcon::Close,
	S(34),
	false))
, _shadow(this)
, _progress(std::make_unique<View::PlaybackProgress>())
, _card(base::make_unique_q<Ayra::PlayerCard>(
	cardParent.get(),
	controller,
	[=] { showItem(); },
	[=](float64 progress, bool finished) { seek(progress, finished); })) {
	setAttribute(Qt::WA_OpaquePaintEvent);
	resize(width(), S(kHeight) + st::lineWidth);

	_card->setOwner(this);
	_card->shownChanges() | rpl::on_next([=](bool shown) {
		_queue->setOn(shown);
	}, lifetime());

	_previous->setTooltip(tr::lng_shortcuts_media_previous(tr::now));
	_next->setTooltip(tr::lng_shortcuts_media_next(tr::now));
	_queue->setTooltip(u"What plays next"_q);
	_close->setTooltip(tr::lng_sr_player_close(tr::now));

	_previous->setClickedCallback([=] { Ayra::PlayerPrevious(_now); });
	_play->setClickedCallback([=] {
		instance()->playPauseCancelClicked(_type);
	});
	_next->setClickedCallback([=] { instance()->next(_type); });
	_name->setClickedCallback([=] { showItem(); });
	_queue->setClickedCallback([=] {
		if (!_card->shown()) {
			updateDropdownsGeometry();
			_card->raise();
		}
		_card->toggle(!_card->shown());
	});
	_close->setClickedCallback([=] { stopAndClose(); });
	_wave->setSeek([=](float64 progress, bool finished) {
		seek(progress, finished);
	});

	_progress->setInLoadingStateChangedCallback([=](bool loading) {
		_wave->setUsable(!loading);
	});
	_progress->setValueChangedCallback([=](float64 value, float64) {
		if (instance()->isSeeking(_type)) {
			return;
		}
		_now.progress = value;
		_wave->setProgress(value);
		_card->setNow(_now);
	});

	setupSpeed();

	instance()->trackChanged(
	) | rpl::filter([=](AudioMsgId::Type type) {
		return (type == _type);
	}) | rpl::on_next([=] {
		handleSongChange();
	}, lifetime());

	rpl::merge(
		instance()->tracksFinished(
		) | rpl::filter([=](AudioMsgId::Type type) {
			return (type == AudioMsgId::Type::Voice);
		}) | rpl::to_empty,
		instance()->stops(AudioMsgId::Type::Voice)
	) | rpl::on_next([=] {
		_voiceIsActive = false;
		const auto currentSong = instance()->current(AudioMsgId::Type::Song);
		const auto songState = instance()->getState(AudioMsgId::Type::Song);
		if (currentSong == songState.id
			&& !IsStoppedOrStopping(songState.state)) {
			setType(AudioMsgId::Type::Song);
		}
	}, lifetime());

	// A song that was just chosen is more important than an old voice message.
	instance()->startsPlay(AudioMsgId::Type::Song) | rpl::on_next([=] {
		if (_type == AudioMsgId::Type::Voice) {
			instance()->stop(AudioMsgId::Type::Voice);
		}
	}, lifetime());

	instance()->updatedNotifier(
	) | rpl::on_next([=](const TrackState &state) {
		handleSongUpdate(state);
	}, lifetime());

	instance()->closePlayerRequests(
	) | rpl::on_next([=] {
		_card->toggle(false);
	}, lifetime());

	style::PaletteChanged() | rpl::on_next([=] {
		update();
	}, lifetime());

	setType(AudioMsgId::Type::Song);
}

Widget::~Widget() = default;

void Widget::setupSpeed() {
	_speed->setClickedCallback([=] {
		const auto now = Ayra::PlayerSpeedValue(_now.id);
		auto next = 1.;
		for (const auto speed : { 1., 1.25, 1.5, 2. }) {
			if (speed > now + 0.01) {
				next = speed;
				break;
			}
		}
		Ayra::SetPlayerSpeed(_now.id, next);
	});
	// The wheel is for any other speed.
	_speed->events() | rpl::filter([](not_null<QEvent*> e) {
		return e->type() == QEvent::Wheel;
	}) | rpl::on_next([=](not_null<QEvent*> e) {
		const auto delta = static_cast<QWheelEvent*>(
			e.get())->angleDelta().y();
		if (delta) {
			const auto now = Ayra::PlayerSpeedValue(_now.id);
			Ayra::SetPlayerSpeed(
				_now.id,
				std::clamp(now + (delta > 0 ? 0.1 : -0.1), 0.5, 2.5));
		}
		e->accept();
	}, _speed->lifetime());

	rpl::merge(
		Core::App().settings().voicePlaybackSpeedChanges() | rpl::to_empty,
		Core::App().settings().audioPlaybackSpeedChanges() | rpl::to_empty
	) | rpl::on_next([=] {
		refreshSpeed();
	}, lifetime());
}

void Widget::refreshSpeed() {
	_speed->setSpeed(Ayra::PlayerSpeedValue(_now.id));
	_card->refreshSpeed();
}

void Widget::setCloseCallback(Fn<void()> callback) {
	_closeCallback = std::move(callback);
}

void Widget::setShowItemCallback(
		Fn<void(not_null<const HistoryItem*>)> callback) {
	_showItemCallback = std::move(callback);
}

void Widget::showItem() {
	const auto document = _now.id.audio();
	const auto context = _now.id.contextId();
	if (document && context && _showItemCallback) {
		if (const auto item = document->owner().message(context)) {
			_card->toggle(false);
			_showItemCallback(item);
		}
	}
}

void Widget::stopAndClose() {
	_voiceIsActive = false;
	if (_type == AudioMsgId::Type::Voice) {
		const auto songData = instance()->current(AudioMsgId::Type::Song);
		const auto songState = instance()->getState(AudioMsgId::Type::Song);
		if (songData == songState.id
			&& !IsStoppedOrStopping(songState.state)) {
			instance()->stop(AudioMsgId::Type::Voice);
			return;
		}
	}
	_card->toggle(false);
	if (_closeCallback) {
		_closeCallback();
	}
}

void Widget::setShadowGeometryToLeft(int x, int y, int w, int h) {
	_shadow->setGeometryToLeft(x, y, w, h);
}

void Widget::showShadowAndDropdowns() {
	_shadow->show();
	if (base::take(_cardHidden)) {
		_card->show();
	}
}

void Widget::hideShadowAndDropdowns() {
	_shadow->hide();
	if (!_card->isHidden()) {
		_cardHidden = true;
		_card->hide();
	}
}

void Widget::updateDropdownsGeometry() {
	const auto parent = _cardParent->rect();
	const auto left = _cardParent->mapFromGlobal(
		mapToGlobal(QPoint(0, 0))).x();
	const auto top = _cardParent->mapFromGlobal(
		mapToGlobal(QPoint(0, S(kHeight)))).y() + S(8);
	const auto width = std::min(this->width() - 2 * S(14), S(400));
	_card->setAvailable(QRect(
		left + this->width() - S(14) - width,
		top,
		width,
		std::max(parent.height() - top - S(16), S(160))));
}

void Widget::raiseDropdowns() {
	_card->raise();
}

void Widget::seek(float64 progress, bool finished) {
	if (!_now.duration || !_now.id) {
		return;
	}
	const auto now = instance()->current(_type);
	if (!(now == _now.id)) {
		return;
	}
	if (!finished && !instance()->isSeeking(_type)) {
		instance()->startSeeking(_type);
	}
	_now.progress = progress;
	_now.position = crl::time(progress * _now.duration);
	_wave->setProgress(progress);
	_card->setNow(_now);
	setTimeText();
	if (finished) {
		_progress->setValue(progress, false);
		instance()->finishSeeking(_type, progress);
	}
}

void Widget::resizeEvent(QResizeEvent *e) {
	updateControlsGeometry();
	updateDropdownsGeometry();
}

void Widget::updateControlsGeometry() {
	const auto middle = S(kHeight) / 2;
	const auto put = [&](not_null<QWidget*> widget, int left) {
		widget->move(left, middle - widget->height() / 2);
	};
	const auto full = width();
	const auto wide = (full >= S(560));
	const auto medium = (full >= S(400));

	auto left = S(wide ? 14 : 10);
	const auto skip = S(wide ? 12 : 6);
	_previous->setVisible(medium);
	if (medium) {
		put(_previous, left);
		left += _previous->width() + S(6);
	}
	put(_play, left);
	left += _play->width() + S(6);
	put(_next, left);
	left += _next->width() + skip;

	auto right = full - S(wide ? 12 : 8);
	right -= _close->width();
	put(_close, right);
	right -= _queue->width() + S(2);
	put(_queue, right);
	const auto speed = Ayra::PlayerSpeedAllowed(_now.id);
	_speed->setVisible(speed);
	if (speed) {
		right -= _speed->width() + S(8);
		put(_speed, right);
	}
	right -= skip;
	if (wide) {
		const auto timeWidth = std::max(
			st::normalFont->width(_time),
			st::normalFont->width(
				(_now.duration >= 3600'000)
					? u"0:00:00 / 0:00:00"_q
					: u"00:00 / 00:00"_q));
		right -= timeWidth;
		_timeRect = QRect(right, 0, timeWidth, S(kHeight));
		right -= skip;
	} else {
		_timeRect = QRect();
	}

	const auto free = std::max(right - left, 0);
	const auto wave = (free >= S(180));
	const auto name = wave
		? std::clamp(free / 3, S(100), S(190))
		: free;
	_name->setGeometry(left, 0, name, S(kHeight));
	_wave->setVisible(wave);
	if (wave) {
		_wave->setGeometry(
			left + name + skip,
			middle - S(17),
			free - name - skip,
			S(34));
	}
	update();
}

void Widget::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	p.fillRect(e->rect(), Ayra::PlayerBarBg());
	if (!_timeRect.isEmpty()) {
		p.setFont(st::normalFont);
		p.setPen(st::windowSubTextFg);
		p.drawText(_timeRect, _time, style::al_right);
	}
}

void Widget::checkForTypeChange() {
	auto hasActiveType = [](AudioMsgId::Type type) {
		const auto current = instance()->current(type);
		const auto state = instance()->getState(type);
		return (current == state.id && !IsStoppedOrStopping(state.state));
	};
	if (hasActiveType(AudioMsgId::Type::Voice)) {
		_voiceIsActive = true;
		setType(AudioMsgId::Type::Voice);
	} else if (!_voiceIsActive && hasActiveType(AudioMsgId::Type::Song)) {
		setType(AudioMsgId::Type::Song);
	}
}

void Widget::setType(AudioMsgId::Type type) {
	if (_type != type) {
		_type = type;
		_lastSongId = AudioMsgId();
		handleSongChange();
		handleSongUpdate(instance()->getState(_type));
		_playlistChangesLifetime = instance()->playlistChanges(
			_type
		) | rpl::on_next([=] {
			handlePlaylistUpdate();
		});
	}
}

void Widget::handleSongUpdate(const TrackState &state) {
	checkForTypeChange();
	const auto document = state.id.audio();
	if (state.id.type() != _type || !document) {
		return;
	}
	if (!_levelsReady) {
		refreshLevels();
	}

	const auto frequency = std::max(state.frequency, 1);
	const auto known = (state.length * 1000LL) / frequency;
	const auto duration = (known > 0) ? known : document->duration();
	const auto longer = (duration >= 3600'000)
		!= (_now.duration >= 3600'000);
	_now.duration = duration;
	_now.loading = document->loading();
	_now.playing = ShowPauseIcon(state.state)
		|| instance()->isSeeking(_type);
	if (!instance()->isSeeking(_type)) {
		_now.position = IsStoppedOrStopping(state.state)
			? 0
			: (state.position * 1000LL) / frequency;
		if (_now.loading) {
			_progress->updateLoadingState(document->progress());
		} else {
			_progress->updateState(state);
		}
	}
	_play->setIcon(_now.loading
		? PlayerIcon::Close
		: _now.playing
		? PlayerIcon::Pause
		: PlayerIcon::Play);
	_play->setAccessibleName(_now.playing
		? tr::lng_shortcuts_media_pause(tr::now)
		: tr::lng_shortcuts_media_play(tr::now));
	_card->setNow(_now);
	setTimeText();
	if (longer) {
		updateControlsGeometry();
	}
}

void Widget::setTimeText() {
	const auto text = Ayra::PlayerTimeText(_now.position)
		+ u" / "_q
		+ Ayra::PlayerTimeText(_now.duration);
	if (_time != text) {
		_time = text;
		update(_timeRect);
	}
}

void Widget::handleSongChange() {
	const auto current = instance()->current(_type);
	const auto document = current.audio();
	if (!current
		|| !document
		|| ((_lastSongId.audio() == document)
			&& (_lastSongId.contextId() == current.contextId()))) {
		return;
	}
	_lastSongId = current;
	_now = Ayra::PlayerNow{
		.id = current,
		.duration = document->duration(),
	};
	const auto texts = Ayra::PlayerTextsFor(current);
	_name->setTexts(texts.name, texts.about);
	_wave->setProgress(0.);
	_card->setTrack(_now);
	_levelsReady = false;
	refreshLevels();
	refreshSpeed();
	handlePlaylistUpdate();
	setTimeText();
	updateControlsGeometry();
}

void Widget::refreshLevels() {
	const auto levels = Ayra::PlayerLevels(_now.id);
	_levelsReady = !levels.isEmpty();
	_wave->setLevels(levels);
	_card->setLevels(levels);
}

void Widget::handlePlaylistUpdate() {
	// The first button also starts the same sound from the beginning.
	_next->setUsable(instance()->nextAvailable(_type));
	_card->refreshQueue();
}

} // namespace Media::Player
