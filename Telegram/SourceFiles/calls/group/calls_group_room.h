// AyraGram: everyone in a group call as floating photos.
#pragma once

#include "ayra/ui/ayra_call.h"
#include "base/timer.h"
#include "calls/group/calls_group_messages.h"
#include "ui/effects/animations.h"
#include "ui/rp_widget.h"

namespace Data {
class GroupCall;
struct GroupCallParticipant;
} // namespace Data

namespace Calls {
class GroupCall;
} // namespace Calls

namespace Calls::Group {

class Room final : public Ui::RpWidget {
public:
	struct MessageMenu {
		Message message;
		QPoint position;
	};

	Room(QWidget *parent, not_null<GroupCall*> call);
	~Room();

	// Where the people may float.
	void setArea(QRect area);
	void setHint(const QString &hint);
	void setPeopleShown(bool shown);

	// Videos have a plain background, only the ears are painted on it.
	void setVideo(bool video);
	void setSpeakingTiles(std::vector<QRect> tiles);

	void setMessages(std::vector<Message> list);

	// For those without a photo.
	[[nodiscard]] static QImage Letters(not_null<PeerData*> peer, int size);

	[[nodiscard]] Ayra::CallLook look() const;
	[[nodiscard]] const QImage &photo(int size);
	[[nodiscard]] float64 myLevel() const {
		return _myLevel;
	}

	[[nodiscard]] rpl::producer<not_null<PeerData*>> clicks() const {
		return _clicks.events();
	}
	[[nodiscard]] rpl::producer<MessageMenu> messageMenus() const {
		return _messageMenus.events();
	}
	[[nodiscard]] rpl::producer<> ticks() const {
		return _ticks.events();
	}

private:
	struct Person;
	struct Bubble;

	void paintEvent(QPaintEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;
	void leaveEventHook(QEvent *e) override;

	void subscribe(not_null<Data::GroupCall*> real);
	void scheduleRefresh();
	void refresh();
	void refreshSpeaking();
	void arrange(bool instant = false);
	void apply(
		not_null<Person*> person,
		const Data::GroupCallParticipant *participant);
	[[nodiscard]] bool tick(crl::time now);
	[[nodiscard]] bool step(not_null<Person*> person, float64 passed);
	void applyLevel(not_null<PeerData*> peer, float64 value);

	[[nodiscard]] Person *find(PeerData *peer) const;
	[[nodiscard]] Person *personAt(QPoint point) const;
	[[nodiscard]] Person *bubbleAt(QPoint point) const;
	[[nodiscard]] QPointF position(not_null<const Person*> person) const;
	[[nodiscard]] QRect outerRect(not_null<const Person*> person) const;
	[[nodiscard]] QRect bubbleRect(not_null<const Person*> person) const;
	void paintPerson(QPainter &p, not_null<Person*> person);
	void paintLabel(QPainter &p, not_null<Person*> person, QPointF center);
	void paintBadge(QPainter &p, not_null<Person*> person, QPointF center);
	void paintBubble(QPainter &p, not_null<Person*> person);
	void validatePhoto(not_null<Person*> person, int size);
	void clearCaches();

	const not_null<GroupCall*> _call;
	Data::GroupCall *_real = nullptr;
	Ayra::CallBackdrop _backdrop;

	std::vector<std::unique_ptr<Person>> _people;
	PeerData *_center = nullptr;
	crl::time _centerSpoke = 0;
	std::vector<Message> _messages;
	base::flat_map<MsgId, crl::time> _messageSeen;

	QRect _area;
	QString _hint;
	std::vector<QRect> _tiles;
	float64 _scale = 1.;
	bool _peopleShown = true;
	bool _video = false;
	bool _started = false;
	float64 _myLevel = 0.;
	float64 _loudest = 0.;

	Person *_pressed = nullptr;
	bool _pressedBubble = false;

	Ui::Animations::Basic _live;
	crl::time _lastTick = 0;
	crl::time _lastBackdrop = 0;
	float64 _seconds = 0.;
	base::Timer _refreshTimer;
	base::Timer _bubbleTimer;

	rpl::event_stream<not_null<PeerData*>> _clicks;
	rpl::event_stream<MessageMenu> _messageMenus;
	rpl::event_stream<> _ticks;

};

} // namespace Calls::Group
