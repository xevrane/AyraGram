// AyraGram: parts of the voice and music player.
#include "ayra/ui/ayra_player.h"

#include "api/api_transcribes.h"
#include "apiwrap.h"
#include "ayra/ui/ayra_chat_lock.h"
#include "ayra/ui/ayra_list.h"
#include "ayra/ui/ayra_notify.h"
#include "ayra/ui/ayra_tint.h"
#include "base/event_filter.h"
#include "base/timer.h"
#include "base/unixtime.h"
#include "boxes/premium_preview_box.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "core/file_location.h"
#include "data/data_document.h"
#include "data/data_document_media.h"
#include "data/data_file_origin.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "dialogs/dialogs_entry.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_item_helpers.h"
#include "lang/lang_keys.h"
#include "main/main_account.h"
#include "main/main_session.h"
#include "media/audio/media_audio.h"
#include "media/player/media_player_instance.h"
#include "storage/localstorage.h"
#include "ui/image/image.h"
#include "ui/painter.h"
#include "ui/text/format_values.h"
#include "ui/ui_utility.h"
#include "ui/userpic_view.h"
#include "ui/widgets/labels.h"
#include "ui/widgets/scroll_area.h"
#include "window/themes/window_theme.h"
#include "window/window_session_controller.h"
#include "styles/style_basic.h"
#include "styles/style_layers.h"
#include "styles/style_widgets.h"

#include <QtGui/QPainterPath>
#include <QtGui/QWheelEvent>
#include <QtWidgets/QApplication>

namespace Ayra {
namespace {

namespace Player = Media::Player;
using Type = AudioMsgId::Type;

constexpr auto kTick = crl::time(33);
constexpr auto kFade = crl::time(180);
constexpr auto kHover = crl::time(140);
constexpr auto kSkip = 5 * crl::time(1000);
constexpr auto kKeepLevels = 60;
constexpr auto kSpeeds = std::array<float64, 4>{ { 1., 1.25, 1.5, 2. } };

[[nodiscard]] int S(int value) {
	return style::ConvertScale(value);
}

[[nodiscard]] float64 E(float64 value) {
	return style::ConvertScaleExact(value);
}

[[nodiscard]] QColor Pick(QColor dark, QColor light) {
	return Window::Theme::IsNightMode() ? Themed(dark) : light;
}

[[nodiscard]] QColor FullBg() {
	return Pick(QColor(0x7a, 0x52, 0xda), st::windowBgActive->c);
}

[[nodiscard]] QColor FullBgOver() {
	return Pick(QColor(0x8b, 0x63, 0xf1), st::windowBgActive->c.lighter(108));
}

[[nodiscard]] QColor WaveFg() {
	return Pick(QColor(0xa4, 0x7b, 0xff), st::windowBgActive->c);
}

[[nodiscard]] QColor WaveBg() {
	return Pick(QColor(0x4a, 0x45, 0x58), QColor(0xc9, 0xc4, 0xd6));
}

[[nodiscard]] QColor DeepBg() {
	return Pick(QColor(0x12, 0x10, 0x16), st::windowBgOver->c);
}

// All icons are drawn in a square of 22 units.
void PaintIcon(
		QPainter &p,
		QPointF center,
		PlayerIcon icon,
		QColor color,
		float64 scale) {
	p.save();
	p.translate(center);
	p.scale(E(scale), E(scale));
	p.translate(-11., -11.);
	auto pen = QPen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
	p.setPen(pen);
	p.setBrush(Qt::NoBrush);
	const auto fill = [&](std::initializer_list<QPointF> points) {
		p.setBrush(color);
		p.drawPolygon(points.begin(), int(points.size()));
		p.setBrush(Qt::NoBrush);
	};
	const auto line = [&](std::initializer_list<QPointF> points) {
		p.drawPolyline(points.begin(), int(points.size()));
	};
	const auto round = [&] {
		auto path = QPainterPath();
		const auto rect = QRectF(4., 4.5, 14., 14.);
		path.arcMoveTo(rect, 150.);
		path.arcTo(rect, 150., -326.);
		p.drawPath(path);
		line({ { 5., 4. }, { 5., 8. }, { 9., 8. } });
	};
	const auto speaker = [&] {
		fill({
			{ 3., 8.8 }, { 6., 8.8 }, { 10., 5.4 },
			{ 10., 16.6 }, { 6., 13.2 }, { 3., 13.2 },
		});
	};
	switch (icon) {
	case PlayerIcon::Play:
		fill({ { 7.5, 5. }, { 17., 11. }, { 7.5, 17. } });
		break;
	case PlayerIcon::Pause:
		pen.setWidthF(3.);
		p.setPen(pen);
		line({ { 7.5, 5.5 }, { 7.5, 16.5 } });
		line({ { 14.5, 5.5 }, { 14.5, 16.5 } });
		break;
	case PlayerIcon::Previous:
		fill({ { 16.5, 5.5 }, { 16.5, 16.5 }, { 8.5, 11. } });
		line({ { 5.8, 5.5 }, { 5.8, 16.5 } });
		break;
	case PlayerIcon::Next:
		fill({ { 5.5, 5.5 }, { 5.5, 16.5 }, { 13.5, 11. } });
		line({ { 16.2, 5.5 }, { 16.2, 16.5 } });
		break;
	case PlayerIcon::Queue:
		line({ { 4., 6. }, { 18., 6. } });
		line({ { 4., 11. }, { 18., 11. } });
		line({ { 4., 16. }, { 12., 16. } });
		break;
	case PlayerIcon::Close:
		line({ { 6., 6. }, { 16., 16. } });
		line({ { 16., 6. }, { 6., 16. } });
		break;
	case PlayerIcon::Back:
		round();
		break;
	case PlayerIcon::Forward:
		p.translate(22., 0.);
		p.scale(-1., 1.);
		round();
		break;
	case PlayerIcon::Repeat:
	case PlayerIcon::RepeatOne: {
		auto path = QPainterPath();
		path.moveTo(4.5, 10.);
		path.lineTo(4.5, 9.);
		path.quadTo(4.5, 6., 7.5, 6.);
		path.lineTo(17., 6.);
		path.moveTo(17.5, 12.);
		path.lineTo(17.5, 13.);
		path.quadTo(17.5, 16., 14.5, 16.);
		path.lineTo(5., 16.);
		p.drawPath(path);
		line({ { 14.5, 3.2 }, { 17.3, 6. }, { 14.5, 8.8 } });
		line({ { 7.5, 13.2 }, { 4.7, 16. }, { 7.5, 18.8 } });
		if (icon == PlayerIcon::RepeatOne) {
			pen.setWidthF(1.5);
			p.setPen(pen);
			line({ { 10.2, 9.7 }, { 11.4, 8.9 }, { 11.4, 13.1 } });
		}
	} break;
	case PlayerIcon::Order:
		line({ { 11., 4. }, { 11., 18. } });
		line({ { 6.8, 13.8 }, { 11., 18. }, { 15.2, 13.8 } });
		break;
	case PlayerIcon::Reverse:
		line({ { 11., 18. }, { 11., 4. } });
		line({ { 6.8, 8.2 }, { 11., 4. }, { 15.2, 8.2 } });
		break;
	case PlayerIcon::Shuffle: {
		auto path = QPainterPath();
		path.moveTo(4., 6.);
		path.lineTo(5.5, 6.);
		path.cubicTo(11., 6., 10.5, 16., 16., 16.);
		path.lineTo(18., 16.);
		path.moveTo(4., 16.);
		path.lineTo(5.5, 16.);
		path.cubicTo(11., 16., 10.5, 6., 16., 6.);
		path.lineTo(18., 6.);
		p.drawPath(path);
		line({ { 15.5, 13.4 }, { 18., 16. }, { 15.5, 18.6 } });
		line({ { 15.5, 3.4 }, { 18., 6. }, { 15.5, 8.6 } });
	} break;
	case PlayerIcon::Volume:
		speaker();
		p.drawArc(QRectF(8.5, 7.5, 7., 7.), -50 * 16, 100 * 16);
		p.drawArc(QRectF(6., 4.5, 13., 13.), -48 * 16, 96 * 16);
		break;
	case PlayerIcon::Muted:
		speaker();
		line({ { 13.8, 8.8 }, { 18.2, 13.2 } });
		line({ { 18.2, 8.8 }, { 13.8, 13.2 } });
		break;
	}
	p.restore();
}

class PlayingWatch final {
public:
	PlayingWatch()
	: _timer([=] { _ticks.fire({}); }) {
		const auto instance = Player::instance();
		rpl::merge(
			instance->updatedNotifier() | rpl::to_empty,
			instance->trackChanged() | rpl::to_empty,
			instance->stops(Type::Voice),
			instance->stops(Type::Song),
			instance->tracksFinished() | rpl::to_empty,
			instance->closePlayerRequests()
		) | rpl::on_next([=] {
			refresh();
		}, _lifetime);
		refresh();
	}

	[[nodiscard]] const PlayingPlace &now() const {
		return _now;
	}
	[[nodiscard]] rpl::producer<PlayingPlace> changes() const {
		return _changes.events();
	}
	[[nodiscard]] rpl::producer<> ticks() const {
		return _ticks.events();
	}

private:
	void refresh() {
		auto now = PlayingPlace();
		const auto type = Player::instance()->getActiveType();
		const auto state = Player::instance()->getState(type);
		const auto document = state.id.audio();
		const auto id = state.id.contextId();
		if (document && id && !Player::IsStoppedOrStopping(state.state)) {
			now.session = document->session().uniqueId();
			now.peer = id.peer;
			now.moving = !Player::IsPaused(state.state)
				&& !Player::IsPausedOrPausing(state.state);
		}
		if (_now == now) {
			return;
		}
		const auto was = std::exchange(_now, now);
		if (!_now.moving) {
			_timer.cancel();
		} else if (!_timer.isActive()) {
			_timer.callEach(kTick);
		}
		_changes.fire_copy(was);
	}

	PlayingPlace _now;
	base::Timer _timer;
	rpl::event_stream<PlayingPlace> _changes;
	rpl::event_stream<> _ticks;
	rpl::lifetime _lifetime;

};

[[nodiscard]] PlayingWatch &Watch() {
	// Never destroyed, the application may be already gone at that time.
	static const auto result = new PlayingWatch();
	return *result;
}

[[nodiscard]] HistoryItem *ItemFor(const AudioMsgId &id) {
	const auto document = id.audio();
	return document ? document->owner().message(id.contextId()) : nullptr;
}

[[nodiscard]] QString WhenText(not_null<const HistoryItem*> item) {
	const auto parsed = ItemDateTime(item);
	const auto time = QLocale().toString(parsed.time(), QLocale::ShortFormat);
	const auto today = QDateTime::currentDateTime().date();
	return (parsed.date() == today)
		? time
		: (parsed.date().addDays(1) == today)
		? tr::lng_player_message_yesterday(tr::now, lt_time, time)
		: tr::lng_player_message_date(
			tr::now,
			lt_date,
			langDayOfMonthFull(parsed.date()),
			lt_time,
			time);
}

[[nodiscard]] not_null<PeerData*> SenderOf(not_null<HistoryItem*> item) {
	return ChatLock::Hidden(item->history()->peer)
		? item->history()->peer
		: item->fromOriginal();
}

// Levels of songs are counted from the file, it takes a moment.
struct Counted {
	base::flat_map<DocumentId, QByteArray> levels;
	base::flat_set<DocumentId> counting;
};

[[nodiscard]] Counted &Levels() {
	static auto result = Counted();
	return result;
}

[[nodiscard]] QByteArray Normalize(const VoiceWaveform &waveform) {
	auto result = QByteArray();
	auto top = 1;
	for (const auto value : waveform) {
		top = std::max(top, int(value));
	}
	result.reserve(waveform.size());
	for (const auto value : waveform) {
		result.push_back(char(std::max(int(value), 0) * 100 / top));
	}
	return result;
}

[[nodiscard]] QByteArray FileLevels(not_null<DocumentData*> document) {
	auto &cache = Levels();
	const auto id = document->id;
	const auto i = cache.levels.find(id);
	if (i != end(cache.levels)) {
		return i->second;
	} else if (cache.counting.contains(id)) {
		return {};
	}
	const auto media = document->activeMediaView();
	const auto bytes = media ? media->bytes() : QByteArray();
	const auto location = document->location(true);
	if (bytes.isEmpty() && location.isEmpty()) {
		return {};
	}
	cache.counting.emplace(id);
	crl::async([=] {
		const auto file = bytes.isEmpty() && location.accessEnable();
		auto result = (file || !bytes.isEmpty())
			? Normalize(audioCountWaveform(location, bytes))
			: QByteArray();
		if (file) {
			location.accessDisable();
		}
		if (result.isEmpty()) {
			result = QByteArray(1, char(0)); // Don't try it again.
		}
		crl::on_main([=] {
			auto &cache = Levels();
			cache.counting.remove(id);
			if (cache.levels.size() >= kKeepLevels) {
				cache.levels.clear();
			}
			cache.levels[id] = result;
		});
	});
	return {};
}

void PaintLetters(QPainter &p, QRectF rect, const QString &name, int radius) {
	struct Pair {
		QColor top;
		QColor bottom;
	};
	static const auto kPairs = std::array<Pair, 5>{ {
		{ QColor(0xc0, 0x62, 0xd8), QColor(0x93, 0x44, 0xb4) },
		{ QColor(0x3f, 0x9b, 0xe0), QColor(0x2b, 0x76, 0xb8) },
		{ QColor(0xe0, 0x87, 0x57), QColor(0xbb, 0x62, 0x38) },
		{ QColor(0x58, 0xa9, 0x6c), QColor(0x3b, 0x84, 0x50) },
		{ QColor(0x7a, 0x6c, 0xf0), QColor(0x57, 0x48, 0xc4) },
	} };
	auto sum = 0;
	for (const auto ch : name) {
		sum = (sum * 31 + ch.unicode()) % 100'003;
	}
	const auto &pair = kPairs[sum % kPairs.size()];
	auto gradient = QLinearGradient(rect.topLeft(), rect.bottomLeft());
	gradient.setColorAt(0., pair.top);
	gradient.setColorAt(1., pair.bottom);
	auto hq = PainterHighQualityEnabler(p);
	p.setPen(Qt::NoPen);
	p.setBrush(gradient);
	p.drawRoundedRect(rect, radius, radius);

	auto letters = QString();
	for (const auto &word : name.split(' ', Qt::SkipEmptyParts)) {
		if (word[0].isLetterOrNumber()) {
			letters += word[0].toUpper();
			if (letters.size() == 2) {
				break;
			}
		}
	}
	p.setPen(QColor(255, 255, 255));
	p.setFont(style::font(
		std::max(int(rect.width() * 0.34), 8),
		style::FontFlag::Bold,
		0));
	p.drawText(rect, letters, style::al_center);
}

// The picture of the sender, or the cover of the song.
struct Picture {
	PeerData *peer = nullptr;
	Ui::PeerUserpicView userpic;
	std::shared_ptr<Data::DocumentMedia> media;
	QString name;
	QImage cover;

	void paint(Painter &p, QRect rect, int radius) {
		if (peer) {
			peer->paintUserpicLeft(
				p,
				userpic,
				rect.x(),
				rect.y(),
				rect.x() * 2 + rect.width(),
				rect.width());
			return;
		}
		const auto ratio = style::DevicePixelRatio();
		if (const auto image = media ? media->thumbnail() : nullptr) {
			if (cover.width() != rect.width() * ratio) {
				cover = image->original().scaled(
					rect.size() * ratio,
					Qt::KeepAspectRatioByExpanding,
					Qt::SmoothTransformation);
			}
			auto hq = PainterHighQualityEnabler(p);
			auto brush = QBrush(cover);
			auto transform = QTransform();
			transform.translate(
				rect.x() - (cover.width() / float64(ratio)
					- rect.width()) / 2.,
				rect.y() - (cover.height() / float64(ratio)
					- rect.height()) / 2.);
			transform.scale(1. / ratio, 1. / ratio);
			brush.setTransform(transform);
			p.setPen(Qt::NoPen);
			p.setBrush(brush);
			p.drawRoundedRect(rect, radius, radius);
			return;
		}
		PaintLetters(p, rect, name, radius);
	}
};

[[nodiscard]] Picture PictureFor(const AudioMsgId &id) {
	auto result = Picture();
	const auto document = id.audio();
	const auto item = ItemFor(id);
	if (id.type() == Type::Voice) {
		if (item) {
			result.peer = SenderOf(item);
			result.peer->loadUserpic();
		}
	} else if (document) {
		result.media = document->createMediaView();
		if (document->hasThumbnail()) {
			document->loadThumbnail(item
				? Data::FileOrigin(item->fullId())
				: Data::FileOrigin());
		}
	}
	result.name = PlayerTextsFor(id).name;
	return result;
}

} // namespace

const PlayingPlace &PlayingNow() {
	return Watch().now();
}

rpl::producer<PlayingPlace> PlayingChanges() {
	return Watch().changes();
}

rpl::producer<> PlayingTicks() {
	return Watch().ticks();
}

bool PlayingIn(not_null<const Dialogs::Entry*> entry) {
	const auto &now = PlayingNow();
	const auto history = entry->asHistory();
	return now.peer
		&& history
		&& (history->peer->id == now.peer)
		&& (history->session().uniqueId() == now.session);
}

QSize EqualizerSize() {
	return QSize(S(13), S(13));
}

void PaintEqualizer(QPainter &p, QPoint position, QColor color) {
	auto hq = PainterHighQualityEnabler(p);
	p.setPen(Qt::NoPen);
	p.setBrush(color);
	const auto size = EqualizerSize();
	const auto moving = PlayingNow().moving;
	const auto now = crl::now();
	const auto width = size.width() * 0.23;
	const auto step = (size.width() - width) / 2.;
	const auto shifts = std::array<int, 3>{ { 0, 500, 250 } };
	for (auto i = 0; i != 3; ++i) {
		const auto phase = ((now + shifts[i]) % 1600) / 1600.;
		const auto wave = (1. - std::cos(phase * 2. * M_PI)) / 2.;
		const auto level = moving ? (0.3 + 0.7 * wave) : 0.3;
		const auto height = size.height() * level;
		p.drawRoundedRect(
			QRectF(
				position.x() + i * step,
				position.y() + size.height() - height,
				width,
				height),
			width / 2.,
			width / 2.);
	}
}

QColor PlayerBarBg() {
	return Pick(QColor(0x19, 0x17, 0x22), st::windowBg->c);
}

PlayerButton::PlayerButton(
	QWidget *parent,
	PlayerIcon icon,
	int size,
	bool full)
: AbstractButton(parent)
, _icon(icon)
, _iconWas(icon)
, _full(full) {
	resize(size, size);
}

void PlayerButton::setIcon(PlayerIcon icon) {
	if (_icon == icon) {
		return;
	}
	_iconWas = std::exchange(_icon, icon);
	if (isVisible()) {
		_change.start([=] { update(); }, 0., 1., kHover);
	}
	update();
}

void PlayerButton::setOn(bool on) {
	if (_on != on) {
		_on = on;
		update();
	}
}

void PlayerButton::setUsable(bool usable) {
	if (_usable != usable) {
		_usable = usable;
		setPointerCursor(usable);
		setAttribute(Qt::WA_TransparentForMouseEvents, !usable);
		update();
	}
}

void PlayerButton::setTooltip(const QString &text) {
	_tooltip = text;
	setAccessibleName(text);
}

QString PlayerButton::tooltipText() const {
	return _tooltip;
}

QPoint PlayerButton::tooltipPos() const {
	return QCursor::pos();
}

bool PlayerButton::tooltipWindowActive() const {
	return Ui::AppInFocus() && Ui::InFocusChain(window());
}

void PlayerButton::onStateChanged(State was, StateChangeSource source) {
	const auto now = isOver() || isDown();
	const auto before = (was & StateFlag::Over) || (was & StateFlag::Down);
	if (now != bool(before)) {
		_over.start(
			[=] { update(); },
			now ? 0. : 1.,
			now ? 1. : 0.,
			kHover);
		if (now && !_tooltip.isEmpty()) {
			Ui::Tooltip::Show(1000, this);
		}
	}
	update();
}

void PlayerButton::leaveEventHook(QEvent *e) {
	Ui::Tooltip::Hide();
	return AbstractButton::leaveEventHook(e);
}

void PlayerButton::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	auto hq = PainterHighQualityEnabler(p);
	const auto over = _over.value((isOver() || isDown()) ? 1. : 0.);
	const auto center = QRectF(rect()).center();
	const auto down = isDown() ? 0.94 : 1.;
	p.setPen(Qt::NoPen);
	auto color = QColor();
	if (_full) {
		p.setBrush(anim::color(FullBg(), FullBgOver(), over));
		const auto radius = width() * down / 2.;
		p.drawEllipse(center, radius, radius);
		color = QColor(255, 255, 255);
	} else {
		auto bg = _on ? SoftAccent(0.14) : st::windowFg->c;
		if (!_on) {
			bg.setAlphaF(0.07 * over);
		} else if (over > 0.) {
			bg.setAlphaF(0.14 + 0.08 * over);
		}
		p.setBrush(bg);
		p.drawEllipse(rect());
		color = _on
			? st::windowActiveTextFg->c
			: anim::color(st::windowSubTextFg, st::windowFg, over);
	}
	if (!_usable) {
		p.setOpacity(0.4);
	}
	const auto scale = down
		* (_full ? (width() / float64(S(38))) : 1.);
	const auto change = _change.value(1.);
	if (change < 1.) {
		p.setOpacity(1. - change);
		PaintIcon(p, center, _iconWas, color, scale * (1. - 0.4 * change));
		p.setOpacity(change);
	}
	PaintIcon(p, center, _icon, color, scale * (0.6 + 0.4 * change));
}

PlayerName::PlayerName(QWidget *parent, bool big)
: AbstractButton(parent)
, _big(big) {
}

void PlayerName::setTexts(const QString &name, const QString &about) {
	_name = name;
	_about = about;
	setAccessibleName(name + u", "_q + about);
	update();
}

void PlayerName::onStateChanged(State was, StateChangeSource source) {
	const auto now = isOver();
	if (now != bool(was & StateFlag::Over)) {
		_over.start(
			[=] { update(); },
			now ? 0. : 1.,
			now ? 1. : 0.,
			kHover);
	}
}

void PlayerName::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	const auto &bold = _big ? st::boxTitleFont : st::semiboldFont;
	const auto &usual = st::normalFont;
	const auto full = bold->height
		+ (_about.isEmpty() ? 0 : (S(1) + usual->height));
	const auto top = (height() - full) / 2;
	p.setFont(bold);
	p.setPen(anim::color(
		st::windowFg,
		st::windowActiveTextFg,
		_over.value(isOver() ? 1. : 0.)));
	p.drawText(
		QRect(0, top, width(), bold->height),
		bold->elided(_name, width()),
		style::al_left);
	if (!_about.isEmpty()) {
		p.setFont(usual);
		p.setPen(st::windowSubTextFg);
		p.drawText(
			QRect(0, top + bold->height + S(1), width(), usual->height),
			usual->elided(_about, width()),
			style::al_left);
	}
}

PlayerSpeed::PlayerSpeed(QWidget *parent) : AbstractButton(parent) {
	resize(S(50), S(30));
	setSpeed(1.);
}

void PlayerSpeed::setSpeed(float64 speed) {
	_text = PlayerSpeedText(speed);
	setAccessibleName(
		tr::lng_mediaview_playback_speed(tr::now, lt_speed, _text));
	update();
}

void PlayerSpeed::onStateChanged(State was, StateChangeSource source) {
	const auto now = isOver() || isDown();
	const auto before = (was & StateFlag::Over) || (was & StateFlag::Down);
	if (now != bool(before)) {
		_over.start(
			[=] { update(); },
			now ? 0. : 1.,
			now ? 1. : 0.,
			kHover);
	}
}

void PlayerSpeed::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	auto hq = PainterHighQualityEnabler(p);
	p.setPen(Qt::NoPen);
	p.setBrush(SoftAccent(
		0.13 + 0.08 * _over.value((isOver() || isDown()) ? 1. : 0.)));
	p.drawRoundedRect(rect(), S(10), S(10));
	p.setFont(st::semiboldFont);
	p.setPen(st::windowActiveTextFg);
	p.drawText(rect(), _text, style::al_center);
}

PlayerWave::PlayerWave(QWidget *parent) : RpWidget(parent) {
	setCursor(style::cur_pointer);
}

void PlayerWave::setLevels(const QByteArray &levels) {
	if (_levels == levels) {
		return;
	}
	_levelsWas = std::exchange(_levels, levels);
	_grow.start([=] {
		_pathSize = QSize();
		update();
	}, 0., 1., crl::time(260), anim::easeOutCirc);
	_pathSize = QSize();
	update();
}

void PlayerWave::setProgress(float64 progress) {
	progress = std::clamp(progress, 0., 1.);
	const auto was = _painted * width();
	const auto now = progress * width();
	_progress = progress;
	// Only a moved line has to be painted again.
	if (std::abs(was - now) * style::DevicePixelRatio() >= 0.25) {
		const auto from = int(std::floor(std::min(was, now))) - 1;
		const auto till = int(std::ceil(std::max(was, now))) + 1;
		_painted = progress;
		update(QRect(from, 0, till - from, height()));
	}
}

void PlayerWave::setUsable(bool usable) {
	_usable = usable;
	setCursor(usable ? style::cur_pointer : style::cur_default);
}

void PlayerWave::seekTo(int x, bool finished) {
	if (_seek && width() > 0) {
		_seek(std::clamp(x / float64(width()), 0., 0.999), finished);
	}
}

void PlayerWave::mousePressEvent(QMouseEvent *e) {
	if (_usable && e->button() == Qt::LeftButton) {
		_seeking = true;
		seekTo(e->pos().x(), false);
	}
}

void PlayerWave::mouseMoveEvent(QMouseEvent *e) {
	if (_seeking) {
		seekTo(e->pos().x(), false);
	}
}

void PlayerWave::mouseReleaseEvent(QMouseEvent *e) {
	if (e->button() == Qt::LeftButton && base::take(_seeking)) {
		seekTo(e->pos().x(), true);
	}
}

void PlayerWave::paintEvent(QPaintEvent *e) {
	if (_pathSize != size()) {
		_pathSize = size();
		_path = QPainterPath();
		const auto step = E(5.);
		const auto line = E(3.);
		const auto count = int((width() + step - line) / step);
		const auto grow = _grow.value(1.);
		const auto level = [&](const QByteArray &levels, int index) {
			const auto size = int(levels.size());
			if (!size) {
				return 0.;
			}
			const auto from = index * size / count;
			const auto till = std::max((index + 1) * size / count, from + 1);
			auto top = 0;
			for (auto i = from; i != std::min(till, size); ++i) {
				top = std::max(top, int(uchar(levels[i])));
			}
			return top / 100.;
		};
		for (auto i = 0; i < count; ++i) {
			const auto now = level(_levels, i);
			const auto value = (grow < 1.)
				? (level(_levelsWas, i) * (1. - grow) + now * grow)
				: now;
			const auto tall = std::max(value * height(), line);
			_path.addRoundedRect(
				QRectF(i * step, (height() - tall) / 2., line, tall),
				line / 2.,
				line / 2.);
		}
	}
	auto p = QPainter(this);
	auto hq = PainterHighQualityEnabler(p);
	const auto played = _progress * width();
	const auto clip = QRectF(e->rect());
	const auto part = [&](float64 from, float64 till, QColor color) {
		const auto rect = QRectF(from, 0, till - from, height()) & clip;
		if (!rect.isEmpty()) {
			p.save();
			p.setClipRect(rect);
			p.fillPath(_path, color);
			p.restore();
		}
	};
	part(0., played, WaveFg());
	part(played, width(), WaveBg());
}

PlayerTexts PlayerTextsFor(const AudioMsgId &id) {
	const auto document = id.audio();
	if (!document) {
		return {};
	}
	const auto item = ItemFor(id);
	auto result = PlayerTexts();
	if (id.type() == Type::Voice) {
		if (!item) {
			result.name = document->isVideoMessage()
				? tr::lng_media_round(tr::now)
				: tr::lng_media_audio(tr::now);
			return result;
		}
		const auto sender = SenderOf(item);
		result.name = (item->out() && !item->isPost()
			&& !ChatLock::Hidden(item->history()->peer))
			? tr::lng_from_you(tr::now)
			: PeerTitle(sender);
		result.about = PeerTitle(item->history()->peer);
		result.when = WhenText(item);
	} else {
		const auto song = document->song();
		result.name = song ? song->title : QString();
		result.about = song ? song->performer : QString();
		if (result.name.isEmpty()) {
			result.name = document->filename().isEmpty()
				? u"Audio"_q
				: document->filename();
		}
		if (result.about.isEmpty() && item) {
			result.about = PeerTitle(item->history()->peer);
		}
	}
	return result;
}

QByteArray PlayerLevels(const AudioMsgId &id) {
	const auto document = id.audio();
	if (!document) {
		return {};
	} else if (const auto voice = document->voice()) {
		if (voice->waveform.isEmpty()) {
			const auto media = document->createMediaView();
			if (media->loaded()) {
				Local::countVoiceWaveform(media.get());
			}
			return {};
		}
		return (voice->waveform[0] < 0)
			? QByteArray()
			: Normalize(voice->waveform);
	}
	return FileLevels(document);
}

QString PlayerTimeText(crl::time duration) {
	const auto text = Ui::FormatDurationText(
		std::max(duration, crl::time()) / 1000);
	return (text.size() == 5 && text.startsWith('0')) ? text.mid(1) : text;
}

QString PlayerSpeedText(float64 speed) {
	return QString::number(base::SafeRound(speed * 100) / 100.) + 'x';
}

float64 PlayerSpeedValue(const AudioMsgId &id) {
	const auto &settings = Core::App().settings();
	return (id.type() == Type::Song)
		? settings.audioPlaybackSpeed()
		: settings.voicePlaybackSpeed();
}

bool PlayerSpeedAllowed(const AudioMsgId &id) {
	return id.changeablePlaybackSpeed()
		&& Media::Audio::SupportsSpeedControl();
}

void SetPlayerSpeed(const AudioMsgId &id, float64 speed) {
	auto &settings = Core::App().settings();
	if (id.type() == Type::Song) {
		settings.setAudioPlaybackSpeed(speed);
	} else {
		settings.setVoicePlaybackSpeed(speed);
	}
	Core::App().saveSettingsDelayed();
	Player::instance()->updatePlaybackSpeed();
}

void PlayerPrevious(const PlayerNow &now) {
	const auto type = now.id.type();
	if (now.position > 3 * crl::time(1000)
		|| !Player::instance()->previousAvailable(type)) {
		Player::instance()->finishSeeking(type, 0.);
	} else {
		Player::instance()->previous(type);
	}
}

class PlayerVolume final : public Ui::RpWidget {
public:
	explicit PlayerVolume(QWidget *parent) : RpWidget(parent) {
		setCursor(style::cur_pointer);
		Core::App().settings().songVolumeChanges(
		) | rpl::on_next([=] {
			update();
		}, lifetime());
	}

private:
	[[nodiscard]] int left() const {
		return S(34);
	}
	void apply(float64 volume) {
		auto &settings = Core::App().settings();
		if (volume > 0.) {
			settings.setRememberedSongVolume(volume);
		}
		settings.setSongVolume(volume);
		Player::mixer()->setSongVolume(volume);
		Core::App().saveSettingsDelayed();
	}
	void choose(int x) {
		const auto full = width() - left() - S(7);
		apply(std::clamp((x - left()) / float64(full), 0., 1.));
	}
	void mousePressEvent(QMouseEvent *e) override {
		if (e->button() != Qt::LeftButton) {
			return;
		} else if (e->pos().x() < left() - S(6)) {
			const auto &settings = Core::App().settings();
			apply((settings.songVolume() > 0.)
				? 0.
				: settings.rememberedSongVolume());
			return;
		}
		_down = true;
		choose(e->pos().x());
	}
	void mouseMoveEvent(QMouseEvent *e) override {
		if (_down) {
			choose(e->pos().x());
		}
	}
	void mouseReleaseEvent(QMouseEvent *e) override {
		_down = false;
	}
	void wheelEvent(QWheelEvent *e) override {
		const auto delta = e->angleDelta().y();
		if (delta) {
			apply(std::clamp(
				Core::App().settings().songVolume()
					+ (delta > 0 ? 0.05 : -0.05),
				0.,
				1.));
		}
		e->accept();
	}
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		auto hq = PainterHighQualityEnabler(p);
		const auto volume = std::clamp(
			float64(Core::App().settings().songVolume()),
			0.,
			1.);
		const auto middle = height() / 2.;
		PaintIcon(
			p,
			QPointF(S(11), middle),
			(volume > 0.) ? PlayerIcon::Volume : PlayerIcon::Muted,
			st::windowSubTextFg->c,
			0.9);
		const auto line = E(4.);
		const auto full = float64(width() - left() - S(7));
		p.setPen(Qt::NoPen);
		p.setBrush(WaveBg());
		p.drawRoundedRect(
			QRectF(left(), middle - line / 2., full, line),
			line / 2.,
			line / 2.);
		p.setBrush(WaveFg());
		p.drawRoundedRect(
			QRectF(left(), middle - line / 2., full * volume, line),
			line / 2.,
			line / 2.);
		p.drawEllipse(
			QPointF(left() + full * volume, middle),
			E(7.),
			E(7.));
	}

	bool _down = false;

};

class PlayerSpeeds final : public Ui::RpWidget {
public:
	PlayerSpeeds(QWidget *parent, Fn<AudioMsgId()> id)
	: RpWidget(parent)
	, _id(std::move(id)) {
		setCursor(style::cur_pointer);
	}

private:
	[[nodiscard]] QRectF cell(int index) const {
		const auto pad = E(3.);
		const auto one = (width() - 2 * pad) / kSpeeds.size();
		return QRectF(pad + index * one, pad, one, height() - 2 * pad);
	}
	void mousePressEvent(QMouseEvent *e) override {
		for (auto i = 0; i != int(kSpeeds.size()); ++i) {
			if (e->button() == Qt::LeftButton
				&& cell(i).contains(e->pos())) {
				SetPlayerSpeed(_id(), kSpeeds[i]);
			}
		}
	}
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush(DeepBg());
		p.drawRoundedRect(rect(), S(12), S(12));
		const auto now = PlayerSpeedValue(_id());
		p.setFont(st::semiboldFont);
		for (auto i = 0; i != int(kSpeeds.size()); ++i) {
			const auto rect = cell(i);
			const auto on = std::abs(kSpeeds[i] - now) < 0.01;
			if (on) {
				p.setPen(Qt::NoPen);
				p.setBrush(SoftAccent(0.2));
				p.drawRoundedRect(rect, S(9), S(9));
			}
			p.setPen(on ? st::windowActiveTextFg : st::windowSubTextFg);
			p.drawText(rect, PlayerSpeedText(kSpeeds[i]), style::al_center);
		}
	}

	const Fn<AudioMsgId()> _id;

};

class PlayerQueue final : public Ui::RpWidget {
public:
	explicit PlayerQueue(QWidget *parent) : RpWidget(parent) {
		setMouseTracking(true);
		PlayingTicks() | rpl::filter([=] {
			return isVisible();
		}) | rpl::on_next([=] {
			for (auto i = 0; i != int(_rows.size()); ++i) {
				if (_rows[i].item == _current.contextId()) {
					update(width() / 2, i * RowHeight(), width(), RowHeight());
				}
			}
		}, lifetime());
	}

	[[nodiscard]] static int RowHeight() {
		return S(50);
	}

	void refresh(const AudioMsgId &current) {
		const auto document = current.audio();
		_current = current;
		_over = -1;
		if (!document) {
			clear();
			return;
		}
		const auto session = &document->session();
		if (_session != session) {
			clear();
			_current = current;
			_session = session;
			_sessionLifetime.destroy();
			session->account().sessionChanges() | rpl::on_next([=] {
				clear();
				_session = nullptr;
			}, _sessionLifetime);
			session->downloaderTaskFinished() | rpl::on_next([=] {
				update();
			}, _sessionLifetime);
			session->data().itemRemoved(
			) | rpl::on_next([=](not_null<const HistoryItem*> item) {
				const auto id = item->fullId();
				if (ranges::contains(_rows, id, &Row::item)) {
					_rows.erase(
						ranges::remove(_rows, id, &Row::item),
						end(_rows));
					resize(width(), int(_rows.size()) * RowHeight());
					update();
				}
			}, _sessionLifetime);
		}
		const auto type = current.type();
		auto ids = Player::instance()->playlistIds(type);
		if (!ranges::contains(ids, current.contextId())) {
			ids = { current.contextId() };
		}
		auto was = std::exchange(_rows, std::vector<Row>());
		_rows.reserve(ids.size());
		for (const auto &id : ids) {
			const auto item = document->owner().message(id);
			const auto media = item ? item->media() : nullptr;
			const auto file = (id == current.contextId())
				? document
				: media
				? media->document()
				: nullptr;
			if (!file || (media && media->ttlSeconds())) {
				continue;
			}
			const auto audio = AudioMsgId(file, id);
			const auto i = ranges::find(was, id, &Row::item);
			if (i != end(was)) {
				_rows.push_back(std::move(*i));
			} else {
				_rows.push_back({ .id = audio, .item = id });
			}
		}
		resize(width(), int(_rows.size()) * RowHeight());
		update();
	}
	[[nodiscard]] int count() const {
		return int(_rows.size());
	}
	[[nodiscard]] int currentTop() const {
		const auto i = ranges::find(_rows, _current.contextId(), &Row::item);
		return (i != end(_rows))
			? (int(i - begin(_rows)) * RowHeight())
			: 0;
	}

private:
	struct Row {
		AudioMsgId id;
		FullMsgId item;
		bool prepared = false;
		Picture picture;
		QString name;
		QString about;
		QString length;
	};

	void clear() {
		_rows.clear();
		_current = AudioMsgId();
		update();
	}
	void choose(int index) {
		if (_over != index) {
			_over = index;
			setCursor((index >= 0)
				? style::cur_pointer
				: style::cur_default);
			update();
		}
	}
	void mouseMoveEvent(QMouseEvent *e) override {
		const auto index = e->pos().y() / RowHeight();
		choose((e->pos().y() >= 0 && index < int(_rows.size()))
			? index
			: -1);
	}
	void leaveEventHook(QEvent *e) override {
		choose(-1);
	}
	void mousePressEvent(QMouseEvent *e) override {
		_pressed = (e->button() == Qt::LeftButton) ? _over : -1;
	}
	void mouseReleaseEvent(QMouseEvent *e) override {
		const auto index = std::exchange(_pressed, -1);
		if (index < 0 || index != _over || index >= int(_rows.size())) {
			return;
		}
		const auto id = _rows[index].id;
		const auto type = id.type();
		if (id.contextId() == _current.contextId()) {
			Player::instance()->playPause(type);
		} else {
			Player::instance()->play(
				id,
				Player::instance()->playlistContext(type));
		}
	}
	void paintEvent(QPaintEvent *e) override {
		auto p = Painter(this);
		const auto clip = e->rect();
		const auto one = RowHeight();
		const auto from = std::max(clip.y() / one, 0);
		const auto till = std::min(
			(clip.y() + clip.height() + one - 1) / one,
			int(_rows.size()));
		for (auto i = from; i < till; ++i) {
			paintRow(p, _rows[i], i);
		}
	}
	void paintRow(Painter &p, Row &row, int index) {
		if (!row.prepared) {
			row.prepared = true;
			row.picture = PictureFor(row.id);
			const auto texts = PlayerTextsFor(row.id);
			row.name = texts.name;
			row.about = texts.when.isEmpty() ? texts.about : texts.when;
			row.length = PlayerTimeText(row.id.audio()->duration());
		}
		const auto voice = (row.id.type() == Type::Voice);
		const auto current = (row.item == _current.contextId());
		const auto rect = QRect(0, index * RowHeight(), width(), RowHeight());
		if (current || index == _over) {
			auto hq = PainterHighQualityEnabler(p);
			p.setPen(Qt::NoPen);
			p.setBrush(SoftAccent(current ? 0.14 : 0.08));
			p.drawRoundedRect(rect, S(12), S(12));
		}
		const auto photo = S(36);
		row.picture.paint(
			p,
			QRect(
				S(10),
				rect.y() + (rect.height() - photo) / 2,
				photo,
				photo),
			S(10));

		auto right = rect.width() - S(10);
		const auto length = st::normalFont->width(row.length);
		right -= length;
		p.setFont(st::normalFont);
		p.setPen(st::windowSubTextFg);
		p.drawText(
			QRect(right, rect.y(), length + 1, rect.height()),
			row.length,
			style::al_left);
		right -= S(12);
		if (current) {
			const auto size = EqualizerSize();
			right -= size.width();
			PaintEqualizer(
				p,
				{ right, rect.y() + (rect.height() - size.height()) / 2 },
				st::windowActiveTextFg->c);
			right -= S(12);
		} else if (voice) {
			const auto item = ItemFor(row.id);
			if (item && item->isIncomingUnreadMedia()) {
				auto hq = PainterHighQualityEnabler(p);
				const auto size = S(8);
				right -= size;
				p.setPen(Qt::NoPen);
				p.setBrush(FullBgOver());
				p.drawEllipse(
					right,
					rect.y() + (rect.height() - size) / 2,
					size,
					size);
				right -= S(12);
			}
		}
		const auto left = S(10) + photo + S(12);
		const auto free = std::max(right - left, 0);
		const auto &bold = st::semiboldFont;
		const auto &usual = st::normalFont;
		const auto top = rect.y()
			+ (rect.height() - bold->height - usual->height) / 2;
		p.setFont(bold);
		p.setPen(st::windowFg);
		p.drawText(
			QRect(left, top, free, bold->height),
			bold->elided(row.name, free),
			style::al_left);
		p.setFont(usual);
		p.setPen(st::windowSubTextFg);
		p.drawText(
			QRect(left, top + bold->height, free, usual->height),
			usual->elided(row.about, free),
			style::al_left);
	}

	Main::Session *_session = nullptr;
	AudioMsgId _current;
	std::vector<Row> _rows;
	int _over = -1;
	int _pressed = -1;
	rpl::lifetime _sessionLifetime;

};

struct PlayerCard::Cover {
	Picture picture;
};

PlayerCard::PlayerCard(
	QWidget *parent,
	not_null<Window::SessionController*> controller,
	Fn<void()> showItem,
	Fn<void(float64 progress, bool finished)> seek)
: RpWidget(parent)
, _controller(controller)
, _showItem(std::move(showItem))
, _picture(std::make_unique<Cover>()) {
	hide();

	_name = Ui::CreateChild<PlayerName>(this, true);
	_name->setClickedCallback(_showItem);
	_textToggle = Ui::CreateChild<TextPill>(
		this,
		u"Show text"_q,
		TextPill::Look::Soft);
	_textToggle->setClickedCallback([=] { toggleText(); });
	_textScroll = Ui::CreateChild<Ui::ScrollArea>(this, st::boxScroll);
	_text = _textScroll->setOwnedWidget(
		object_ptr<Ui::FlatLabel>(_textScroll, st::boxLabel)).data();
	_text->setSelectable(true);

	_wave = Ui::CreateChild<PlayerWave>(this);
	_wave->setSeek(seek);

	const auto jump = [=](crl::time by) {
		if (_now.duration > 0) {
			seek(std::clamp(
				(_now.position + by) / float64(_now.duration),
				0.,
				0.999), true);
		}
	};
	_left = Ui::CreateChild<PlayerButton>(
		this,
		PlayerIcon::Back,
		S(40),
		false);
	_left->setClickedCallback([=] {
		if (_now.voice()) {
			jump(-kSkip);
			return;
		}
		using Media::RepeatMode;
		auto &settings = Core::App().settings();
		const auto mode = settings.playerRepeatMode();
		settings.setPlayerRepeatMode((mode == RepeatMode::None)
			? RepeatMode::All
			: (mode == RepeatMode::All)
			? RepeatMode::One
			: RepeatMode::None);
		Core::App().saveSettingsDelayed();
	});
	_previous = Ui::CreateChild<PlayerButton>(
		this,
		PlayerIcon::Previous,
		S(40),
		false);
	_previous->setTooltip(tr::lng_shortcuts_media_previous(tr::now));
	_previous->setClickedCallback([=] { PlayerPrevious(_now); });
	_play = Ui::CreateChild<PlayerButton>(
		this,
		PlayerIcon::Play,
		S(50),
		true);
	_play->setClickedCallback([=] {
		Player::instance()->playPauseCancelClicked(_now.id.type());
	});
	_next = Ui::CreateChild<PlayerButton>(
		this,
		PlayerIcon::Next,
		S(40),
		false);
	_next->setTooltip(tr::lng_shortcuts_media_next(tr::now));
	_next->setClickedCallback([=] {
		Player::instance()->next(_now.id.type());
	});
	_forward = Ui::CreateChild<PlayerButton>(
		this,
		PlayerIcon::Forward,
		S(40),
		false);
	_forward->setTooltip(u"5 seconds forward"_q);
	_forward->setClickedCallback([=] { jump(kSkip); });

	_speeds = Ui::CreateChild<PlayerSpeeds>(this, [=] { return _now.id; });
	_volume = Ui::CreateChild<PlayerVolume>(this);
	_order = Ui::CreateChild<PlayerButton>(
		this,
		PlayerIcon::Order,
		S(34),
		false);
	_order->setClickedCallback([=] {
		using Media::OrderMode;
		auto &settings = Core::App().settings();
		const auto mode = settings.playerOrderMode();
		settings.setPlayerOrderMode((mode == OrderMode::Default)
			? OrderMode::Shuffle
			: (mode == OrderMode::Shuffle)
			? OrderMode::Reverse
			: OrderMode::Default);
		Core::App().saveSettingsDelayed();
	});

	_scroll = Ui::CreateChild<Ui::ScrollArea>(this, st::boxScroll);
	_queue = _scroll->setOwnedWidget(
		object_ptr<PlayerQueue>(_scroll)).data();

	rpl::merge(
		Core::App().settings().playerRepeatModeValue() | rpl::to_empty,
		Core::App().settings().playerOrderModeValue() | rpl::to_empty
	) | rpl::on_next([=] {
		refreshRepeat();
	}, lifetime());
}

PlayerCard::~PlayerCard() = default;

void PlayerCard::refreshRepeat() {
	using Media::OrderMode;
	using Media::RepeatMode;
	const auto &settings = Core::App().settings();
	const auto order = settings.playerOrderMode();
	_order->setIcon((order == OrderMode::Shuffle)
		? PlayerIcon::Shuffle
		: (order == OrderMode::Reverse)
		? PlayerIcon::Reverse
		: PlayerIcon::Order);
	_order->setOn(order != OrderMode::Default);
	_order->setTooltip((order == OrderMode::Shuffle)
		? tr::lng_audio_player_shuffle(tr::now)
		: (order == OrderMode::Reverse)
		? tr::lng_audio_player_reverse(tr::now)
		: u"In order"_q);
	if (_now.voice()) {
		_left->setIcon(PlayerIcon::Back);
		_left->setOn(false);
		_left->setTooltip(u"5 seconds back"_q);
		return;
	}
	const auto repeat = settings.playerRepeatMode();
	_left->setIcon((repeat == RepeatMode::One)
		? PlayerIcon::RepeatOne
		: PlayerIcon::Repeat);
	_left->setOn(repeat != RepeatMode::None);
	_left->setTooltip((repeat == RepeatMode::One)
		? u"Repeat this song"_q
		: (repeat == RepeatMode::All)
		? u"Repeat all songs"_q
		: u"Don't repeat"_q);
}

void PlayerCard::setTrack(const PlayerNow &now) {
	_now = now;
	const auto texts = PlayerTextsFor(now.id);
	_name->setTexts(texts.name, texts.when.isEmpty()
		? texts.about
		: (texts.about + QString::fromUtf8(" \xC2\xB7 ") + texts.when));
	_picture->picture = PictureFor(now.id);
	_wave->setProgress(0.);
	refreshRepeat();

	_trackLifetime.destroy();
	_textShown = false;
	if (const auto document = now.id.audio()) {
		const auto id = now.id.contextId();
		const auto session = &document->session();
		session->downloaderTaskFinished() | rpl::on_next([=] {
			update(_cover);
		}, _trackLifetime);
		rpl::merge(
			session->data().itemResizeRequest(),
			session->data().itemViewRefreshRequest()
		) | rpl::filter([=](not_null<const HistoryItem*> item) {
			return (item->fullId() == id);
		}) | rpl::on_next([=] {
			crl::on_main(this, [=] { refreshText(); });
		}, _trackLifetime);
	}
	refreshText();
	refreshQueue();
	update();
}

void PlayerCard::setNow(const PlayerNow &now) {
	const auto seconds = [](crl::time value) { return value / 1000; };
	const auto text = (seconds(_now.position) != seconds(now.position))
		|| (seconds(_now.duration) != seconds(now.duration));
	const auto icon = (_now.playing != now.playing)
		|| (_now.loading != now.loading);
	_now = now;
	if (!_shown) {
		return;
	}
	_wave->setProgress(now.progress);
	_wave->setUsable(!now.loading);
	if (icon) {
		_play->setIcon(now.loading
			? PlayerIcon::Close
			: now.playing
			? PlayerIcon::Pause
			: PlayerIcon::Play);
	}
	if (text) {
		update(_times);
	}
}

void PlayerCard::setLevels(const QByteArray &levels) {
	_wave->setLevels(levels);
}

void PlayerCard::refreshSpeed() {
	_speeds->update();
}

void PlayerCard::refreshQueue() {
	if (!_now.id) {
		return;
	}
	_previous->setUsable(true);
	_next->setUsable(Player::instance()->nextAvailable(_now.id.type()));
	if (!_shown) {
		return;
	}
	const auto was = _queue->count();
	_queue->refresh(_now.id);
	if (was != _queue->count()) {
		relayout();
	}
	const auto top = _queue->currentTop();
	if (top < _scroll->scrollTop()
		|| (top + PlayerQueue::RowHeight()
			> _scroll->scrollTop() + _scroll->height())) {
		_scroll->scrollToY(std::max(top - PlayerQueue::RowHeight(), 0));
	}
	update(_header);
}

void PlayerCard::toggleText() {
	const auto item = ItemFor(_now.id);
	const auto document = _now.id.audio();
	if (!item || !document) {
		return;
	}
	const auto session = &item->history()->session();
	auto &transcribes = session->api().transcribes();
	const auto &entry = transcribes.entry(item);
	if (entry.pending) {
		return;
	} else if (!entry.result.isEmpty() || entry.failed || entry.toolong) {
		_textShown = !_textShown;
		if (_textShown != entry.shown) {
			transcribes.toggle(item);
		}
		refreshText();
		return;
	}
	if (!session->premium() && !transcribes.onDevice(item)) {
		if (!transcribes.freeFor(item) && !transcribes.trialsCount()) {
			const auto until = transcribes.trialsRefreshAt();
			if (until && base::unixtime::now() < until) {
				ShowPremiumPreviewBox(
					_controller,
					PremiumFeature::VoiceToText);
				return;
			}
		}
		if (document->duration() > transcribes.trialsMaxLengthMs()) {
			_controller->uiShow()->showToast(
				tr::lng_audio_transcribe_long(tr::now));
			return;
		}
	}
	_textShown = true;
	transcribes.toggle(item);
	refreshText();
}

void PlayerCard::refreshText() {
	const auto item = ItemFor(_now.id);
	const auto allowed = item
		&& _now.voice()
		&& item->isHistoryEntry()
		&& !item->isLocal()
		&& !item->isScheduled()
		&& !(item->media() && item->media()->ttlSeconds())
		&& !ChatLock::Hidden(item->history()->peer);
	auto text = QString();
	if (allowed) {
		auto &transcribes = item->history()->session().api().transcribes();
		const auto &entry = transcribes.entry(item);
		if (entry.shown && !entry.result.isEmpty()) {
			_textShown = true;
		}
		if (_textShown) {
			text = entry.toolong
				? tr::lng_audio_transcribe_long(tr::now)
				: entry.failed
				? tr::lng_attach_failed(tr::now)
				: !entry.result.isEmpty()
				? (entry.result + (entry.pending ? u" ..."_q : QString()))
				: entry.pending
				? u"Getting the text..."_q
				: QString();
		}
	}
	_textToggle->setVisible(allowed && (!_shown || _cache.isNull()));
	_textAllowed = allowed;
	_textToggle->setText(text.isEmpty() ? u"Show text"_q : u"Hide text"_q);
	if (_shownText != text) {
		_shownText = text;
		_text->setText(text);
	}
	relayout();
}

void PlayerCard::setAvailable(QRect rect) {
	if (_available != rect) {
		_available = rect;
		relayout();
	}
}

void PlayerCard::relayout() {
	if (_available.isEmpty()) {
		return;
	}
	const auto shadow = NotifyShadow();
	const auto pad = S(18);
	const auto full = _available.width();
	const auto inner = full - 2 * pad;
	const auto left = shadow + pad;
	const auto children = _cache.isNull();
	auto top = shadow + pad;

	_cover = QRect(left, top, S(56), S(56));
	auto nameRight = left + inner;
	if (_textAllowed) {
		_textToggle->move(
			nameRight - _textToggle->width(),
			top + (_cover.height() - _textToggle->height()) / 2);
		nameRight = _textToggle->x() - S(8);
	}
	const auto nameLeft = left + _cover.width() + S(13);
	_name->setGeometry(
		nameLeft,
		top,
		std::max(nameRight - nameLeft, 0),
		_cover.height());
	top += _cover.height();

	const auto withText = !_shownText.isEmpty();
	if (withText) {
		top += S(12);
		const auto textWidth = inner - 2 * S(14);
		_text->resizeToWidth(textWidth - S(6));
		const auto height = std::min(_text->height(), S(116));
		_textBg = QRect(left, top, inner, height + 2 * S(11));
		_textScroll->setGeometry(
			left + S(14),
			top + S(11),
			textWidth,
			height);
		top += _textBg.height();
	} else {
		_textBg = QRect();
	}
	_textScroll->setVisible(withText && children);

	top += S(14);
	_wave->setGeometry(left, top, inner, S(52));
	top += _wave->height() + S(4);
	_times = QRect(left, top, inner, st::normalFont->height);
	top += _times.height() + S(2);

	const auto gap = S(12);
	auto x = left + (inner - 4 * S(40) - S(50) - 4 * gap) / 2;
	for (const auto button : { _left, _previous, _play, _next, _forward }) {
		button->move(x, top + (S(50) - button->height()) / 2);
		x += button->width() + gap;
	}
	top += S(50);

	const auto speeds = PlayerSpeedAllowed(_now.id);
	_speeds->setVisible(speeds && children);
	if (speeds) {
		top += S(12);
		_speeds->setGeometry(left, top, inner, S(36));
		top += _speeds->height();
	}
	top += S(12);
	const auto song = !_now.voice();
	_order->setVisible(song && children);
	_volume->setGeometry(
		left,
		top,
		inner - (song ? (_order->width() + S(8)) : 0),
		S(26));
	_order->move(
		left + inner - _order->width(),
		top + (_volume->height() - _order->height()) / 2);
	top += _volume->height() + S(14);

	_line = top;
	const auto header = S(12) + S(20) + S(8);
	const auto bottom = S(10);
	const auto rows = _queue->count() * PlayerQueue::RowHeight();
	const auto till = shadow + _available.height();
	const auto free = till - top - header - bottom;
	const auto list = std::min({ rows, free, 6 * PlayerQueue::RowHeight() });
	const auto withList = (list >= PlayerQueue::RowHeight());
	_scroll->setVisible(withList && children);
	if (withList) {
		_header = QRect(left, top + S(12), inner, S(20));
		_scroll->setGeometry(
			shadow + S(8),
			top + header,
			full - 2 * S(8),
			list);
		_queue->resize(_scroll->width() - S(4), rows);
		top += header + list + bottom;
	} else {
		_header = QRect();
		top += S(4);
	}

	setGeometry(
		_available.x() - shadow,
		_available.y() - shadow,
		full + 2 * shadow,
		top + shadow);
	update();
}

void PlayerCard::showChildren(bool shown) {
	for (const auto child : children()) {
		if (child->isWidgetType()) {
			static_cast<QWidget*>(child)->setVisible(shown);
		}
	}
	if (shown) {
		_textToggle->setVisible(_textAllowed);
		relayout();
	}
}

void PlayerCard::toggle(bool shown) {
	if (_shown == shown || (shown && !_now.id)) {
		return;
	}
	_shown = shown;
	_shownChanges.fire_copy(shown);
	if (shown) {
		_cache = QPixmap();
		showChildren(true);
		_queue->refresh(_now.id);
		relayout();
		_scroll->scrollToY(std::max(
			_queue->currentTop() - PlayerQueue::RowHeight(),
			0));
		_wave->setProgress(_now.progress);
		_play->setIcon(_now.loading
			? PlayerIcon::Close
			: _now.playing
			? PlayerIcon::Pause
			: PlayerIcon::Play);
		watchOutside();
	} else {
		_outside = nullptr;
	}
	const auto from = _showing.value(shown ? 0. : 1.);
	_showing.stop();
	if (_cache.isNull()) {
		_cache = Ui::GrabWidget(this);
	}
	showChildren(false);
	show();
	_showing.start([=] {
		update();
		if (!_showing.animating()) {
			_cache = QPixmap();
			if (_shown) {
				showChildren(true);
			} else {
				hide();
			}
		}
	}, from, shown ? 1. : 0., kFade, anim::easeOutCirc);
}

void PlayerCard::watchOutside() {
	const auto filter = base::install_event_filter(this, qApp, [=](
			not_null<QEvent*> e) {
		const auto type = e->type();
		if (type == QEvent::MouseButtonPress) {
			const auto global = static_cast<QMouseEvent*>(
				e.get())->globalPosition().toPoint();
			const auto shadow = NotifyShadow();
			const auto inside = rect().marginsRemoved(
				{ shadow, shadow, shadow, shadow }
			).contains(mapFromGlobal(global));
			const auto owner = _owner
				&& _owner->rect().contains(_owner->mapFromGlobal(global));
			if (!inside && !owner) {
				crl::on_main(this, [=] { toggle(false); });
			}
		} else if ((type == QEvent::ShortcutOverride
				|| type == QEvent::KeyPress)
			&& isVisible()
			&& window()->isActiveWindow()
			&& !_controller->isLayerShown()
			&& (static_cast<QKeyEvent*>(e.get())->key() == Qt::Key_Escape)) {
			if (type == QEvent::KeyPress) {
				crl::on_main(this, [=] { toggle(false); });
			} else {
				e->accept();
			}
			return base::EventFilterResult::Cancel;
		}
		return base::EventFilterResult::Continue;
	});
	_outside = base::unique_qptr<QObject>(filter.get());
}

void PlayerCard::paintEvent(QPaintEvent *e) {
	auto p = Painter(this);
	if (!_cache.isNull()) {
		const auto shown = _showing.value(_shown ? 1. : 0.);
		p.setOpacity(shown);
		p.translate(0, -(1. - shown) * S(10));
		p.drawPixmap(0, 0, _cache);
		return;
	}
	const auto shadow = NotifyShadow();
	const auto card = rect().marginsRemoved(
		{ shadow, shadow, shadow, shadow });
	PaintNotifyCard(p, card, S(20));

	if (_cover.intersects(e->rect())) {
		_picture->picture.paint(p, _cover, S(14));
	}
	if (!_textBg.isEmpty()) {
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush(DeepBg());
		p.drawRoundedRect(_textBg, S(13), S(13));
	}
	p.setFont(st::normalFont);
	p.setPen(st::windowSubTextFg);
	p.drawText(
		_times,
		PlayerTimeText(_now.position),
		style::al_left);
	p.drawText(
		_times,
		'-' + PlayerTimeText(
			// Both times change at the same moment.
			(_now.duration / 1000 - _now.position / 1000) * 1000),
		style::al_right);
	if (!_header.isEmpty()) {
		auto line = st::windowFg->c;
		line.setAlphaF(0.08);
		p.fillRect(card.x(), _line, card.width(), st::lineWidth, line);
		p.drawText(
			_header,
			(_now.voice()
				? u"plays the next one by itself"_q
				: CountText(
					Player::instance()->playlistCount(Type::Song),
					u"song"_q)),
			style::al_right);
		p.setFont(st::semiboldFont);
		p.setPen(st::windowFg);
		p.drawText(
			_header,
			_now.voice() ? u"Voice messages"_q : u"Songs"_q,
			style::al_left);
	}
}

} // namespace Ayra
