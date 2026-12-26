/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "ayra/ui/ayra_player.h"
#include "base/object_ptr.h"
#include "data/data_audio_msg_id.h"
#include "ui/rp_widget.h"

class HistoryItem;

namespace Ui {
class PlainShadow;
} // namespace Ui

namespace Media::View {
class PlaybackProgress;
} // namespace Media::View

namespace Window {
class SessionController;
} // namespace Window

namespace Media::Player {

struct TrackState;

// AyraGram: the bar of our player, see ayra/ui/ayra_player.h for its parts.
class Widget final : public Ui::RpWidget {
public:
	Widget(
		QWidget *parent,
		not_null<Ui::RpWidget*> cardParent,
		not_null<Window::SessionController*> controller);
	~Widget();

	void setCloseCallback(Fn<void()> callback);
	void setShowItemCallback(Fn<void(not_null<const HistoryItem*>)> callback);
	void stopAndClose();
	void setShadowGeometryToLeft(int x, int y, int w, int h);
	void hideShadowAndDropdowns();
	void showShadowAndDropdowns();
	void updateDropdownsGeometry();
	void raiseDropdowns();

private:
	void resizeEvent(QResizeEvent *e) override;
	void paintEvent(QPaintEvent *e) override;

	void setupSpeed();
	void showItem();
	void seek(float64 progress, bool finished);
	void updateControlsGeometry();

	void checkForTypeChange();
	void setType(AudioMsgId::Type type);
	void handleSongUpdate(const TrackState &state);
	void handleSongChange();
	void handlePlaylistUpdate();
	void refreshLevels();
	void refreshSpeed();
	void setTimeText();

	const not_null<Window::SessionController*> _controller;
	const not_null<Ui::RpWidget*> _cardParent;

	// We display all the controls according to _type.
	// We switch to Type::Voice if a voice/video message is played.
	// We switch to Type::Song only if _voiceIsActive == false.
	// We change _voiceIsActive to false only manually or from tracksFinished().
	AudioMsgId::Type _type = AudioMsgId::Type::Unknown;
	AudioMsgId _lastSongId;
	bool _voiceIsActive = false;
	Fn<void()> _closeCallback;
	Fn<void(not_null<const HistoryItem*>)> _showItemCallback;

	Ayra::PlayerNow _now;
	bool _levelsReady = false;
	bool _cardHidden = false;
	QString _time;
	QRect _timeRect;

	const not_null<Ayra::PlayerButton*> _previous;
	const not_null<Ayra::PlayerButton*> _play;
	const not_null<Ayra::PlayerButton*> _next;
	const not_null<Ayra::PlayerName*> _name;
	const not_null<Ayra::PlayerWave*> _wave;
	const not_null<Ayra::PlayerSpeed*> _speed;
	const not_null<Ayra::PlayerButton*> _queue;
	const not_null<Ayra::PlayerButton*> _close;
	object_ptr<Ui::PlainShadow> _shadow = { nullptr };
	std::unique_ptr<View::PlaybackProgress> _progress;
	base::unique_qptr<Ayra::PlayerCard> _card;

	rpl::lifetime _playlistChangesLifetime;

};

} // namespace Media::Player
