// AyraGram: parts of the voice and music player.
#pragma once

#include "base/unique_qptr.h"
#include "data/data_audio_msg_id.h"
#include "ui/abstract_button.h"
#include "ui/effects/animations.h"
#include "ui/rp_widget.h"
#include "ui/widgets/tooltip.h"

#include <QtGui/QPainterPath>

class HistoryItem;
class PeerData;

namespace Data {
class DocumentMedia;
} // namespace Data

namespace Dialogs {
class Entry;
} // namespace Dialogs

namespace Media::Player {
struct TrackState;
} // namespace Media::Player

namespace Ui {
class FlatLabel;
class ScrollArea;
} // namespace Ui

namespace Window {
class SessionController;
} // namespace Window

namespace Ayra {

class TextPill;

// The chat the sound comes from, it has small moving lines in the list.
struct PlayingPlace {
	uint64 session = 0;
	PeerId peer = 0;
	bool moving = false;

	friend inline bool operator==(
		const PlayingPlace &,
		const PlayingPlace &) = default;
};
[[nodiscard]] const PlayingPlace &PlayingNow();
[[nodiscard]] rpl::producer<PlayingPlace> PlayingChanges(); // The old one.
[[nodiscard]] rpl::producer<> PlayingTicks();
[[nodiscard]] bool PlayingIn(not_null<const Dialogs::Entry*> entry);
[[nodiscard]] QSize EqualizerSize();
void PaintEqualizer(QPainter &p, QPoint position, QColor color);

[[nodiscard]] QColor PlayerBarBg();

enum class PlayerIcon {
	Play,
	Pause,
	Previous,
	Next,
	Queue,
	Close,
	Back,
	Forward,
	Repeat,
	RepeatOne,
	Order,
	Shuffle,
	Reverse,
	Volume,
	Muted,
};

class PlayerButton final
	: public Ui::AbstractButton
	, public Ui::AbstractTooltipShower {
public:
	PlayerButton(QWidget *parent, PlayerIcon icon, int size, bool full);

	void setIcon(PlayerIcon icon);
	void setOn(bool on);
	void setUsable(bool usable);
	void setTooltip(const QString &text);

	QString tooltipText() const override;
	QPoint tooltipPos() const override;
	bool tooltipWindowActive() const override;

private:
	void paintEvent(QPaintEvent *e) override;
	void onStateChanged(State was, StateChangeSource source) override;
	void leaveEventHook(QEvent *e) override;

	PlayerIcon _icon = PlayerIcon::Play;
	PlayerIcon _iconWas = PlayerIcon::Play;
	const bool _full = false;
	bool _on = false;
	bool _usable = true;
	QString _tooltip;
	Ui::Animations::Simple _over;
	Ui::Animations::Simple _change;

};

// Two lines of text that can be clicked.
class PlayerName final : public Ui::AbstractButton {
public:
	PlayerName(QWidget *parent, bool big);

	void setTexts(const QString &name, const QString &about);

private:
	void paintEvent(QPaintEvent *e) override;
	void onStateChanged(State was, StateChangeSource source) override;

	const bool _big = false;
	QString _name;
	QString _about;
	Ui::Animations::Simple _over;

};

class PlayerSpeed final : public Ui::AbstractButton {
public:
	explicit PlayerSpeed(QWidget *parent);

	void setSpeed(float64 speed);

private:
	void paintEvent(QPaintEvent *e) override;
	void onStateChanged(State was, StateChangeSource source) override;

	QString _text;
	Ui::Animations::Simple _over;

};

// The sound as lines, a place in it can be chosen with the mouse.
class PlayerWave final : public Ui::RpWidget {
public:
	explicit PlayerWave(QWidget *parent);

	void setLevels(const QByteArray &levels); // From 0 to 100, or empty.
	void setProgress(float64 progress);
	void setUsable(bool usable);
	void setSeek(Fn<void(float64 progress, bool finished)> callback) {
		_seek = std::move(callback);
	}
	[[nodiscard]] bool seeking() const {
		return _seeking;
	}

private:
	void paintEvent(QPaintEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;

	void seekTo(int x, bool finished);

	QByteArray _levels;
	QByteArray _levelsWas;
	QPainterPath _path;
	QSize _pathSize;
	Ui::Animations::Simple _grow;
	float64 _progress = 0.;
	float64 _painted = 0.; // The progress that is on the screen.
	bool _usable = true;
	bool _seeking = false;
	Fn<void(float64, bool)> _seek;

};

// What is playing now, the same for the bar and for the card.
struct PlayerNow {
	AudioMsgId id;
	bool playing = false;
	bool loading = false;
	float64 progress = 0.;
	crl::time position = 0;
	crl::time duration = 0;

	[[nodiscard]] bool voice() const {
		return id.type() == AudioMsgId::Type::Voice;
	}
};

struct PlayerTexts {
	QString name;
	QString about; // The chat, or who sings.
	QString when;
};
[[nodiscard]] PlayerTexts PlayerTextsFor(const AudioMsgId &id);
[[nodiscard]] QByteArray PlayerLevels(const AudioMsgId &id);

[[nodiscard]] QString PlayerTimeText(crl::time duration);
[[nodiscard]] QString PlayerSpeedText(float64 speed);
[[nodiscard]] float64 PlayerSpeedValue(const AudioMsgId &id);
[[nodiscard]] bool PlayerSpeedAllowed(const AudioMsgId &id);
void SetPlayerSpeed(const AudioMsgId &id, float64 speed);
void PlayerPrevious(const PlayerNow &now);

class PlayerQueue;
class PlayerSpeeds;
class PlayerVolume;

class PlayerCard final : public Ui::RpWidget {
public:
	PlayerCard(
		QWidget *parent,
		not_null<Window::SessionController*> controller,
		Fn<void()> showItem,
		Fn<void(float64 progress, bool finished)> seek);
	~PlayerCard();

	void setTrack(const PlayerNow &now);
	void setNow(const PlayerNow &now);
	void setLevels(const QByteArray &levels);
	void refreshQueue();
	void refreshSpeed();

	// The place for the card itself, without the shadow.
	void setAvailable(QRect rect);

	void toggle(bool shown);
	[[nodiscard]] bool shown() const {
		return _shown;
	}
	[[nodiscard]] rpl::producer<bool> shownChanges() const {
		return _shownChanges.events();
	}
	void setOwner(not_null<QWidget*> owner) {
		_owner = owner.get();
	}

private:
	struct Cover;

	void paintEvent(QPaintEvent *e) override;

	void relayout();
	void refreshText();
	void toggleText();
	void refreshRepeat();
	void showChildren(bool shown);
	void watchOutside();

	const not_null<Window::SessionController*> _controller;
	const Fn<void()> _showItem;
	QPointer<QWidget> _owner;
	PlayerNow _now;
	QRect _available;

	PlayerName *_name = nullptr;
	TextPill *_textToggle = nullptr;
	Ui::ScrollArea *_textScroll = nullptr;
	QPointer<Ui::FlatLabel> _text;
	PlayerWave *_wave = nullptr;
	PlayerButton *_left = nullptr; // Back 5 seconds, or repeat for songs.
	PlayerButton *_previous = nullptr;
	PlayerButton *_play = nullptr;
	PlayerButton *_next = nullptr;
	PlayerButton *_forward = nullptr;
	PlayerSpeeds *_speeds = nullptr;
	PlayerVolume *_volume = nullptr;
	PlayerButton *_order = nullptr;
	Ui::ScrollArea *_scroll = nullptr;
	QPointer<PlayerQueue> _queue;

	std::unique_ptr<Cover> _picture;
	QRect _cover;
	QRect _textBg;
	QRect _times;
	int _line = 0;
	QRect _header;
	QString _shownText;
	bool _textShown = false;
	bool _textAllowed = false;

	bool _shown = false;
	QPixmap _cache;
	Ui::Animations::Simple _showing;
	rpl::event_stream<bool> _shownChanges;
	base::unique_qptr<QObject> _outside;
	rpl::lifetime _trackLifetime;

};

} // namespace Ayra
