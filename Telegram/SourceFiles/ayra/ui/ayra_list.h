// AyraGram: one list for quick jump, catch up and saved messages.
#pragma once

#include "data/data_file_origin.h"
#include "ui/abstract_button.h"
#include "ui/effects/animations.h"
#include "ui/effects/hover_glide.h"
#include "ui/rp_widget.h"
#include "ui/text/text.h"
#include "ui/userpic_view.h"

class DocumentData;
class HistoryItem;
class PeerData;
class PhotoData;

namespace Data {
class DocumentMedia;
class PhotoMedia;
} // namespace Data

namespace Main {
class Session;
} // namespace Main

namespace Ui {
class BoxContent;
} // namespace Ui

namespace Ayra {

struct ListItem {
	// What is shown on the left, the first one that is set.
	PeerData *peer = nullptr;
	PhotoData *photo = nullptr;
	DocumentData *document = nullptr;
	const style::icon *icon = nullptr;
	Data::FileOrigin origin;
	bool blurred = false; // Hidden under a spoiler.

	QString title;
	QString text;
	QString right;
	QString hover; // Instead of the right text, for the chosen row.
	QString badge; // A count, or a text above a picture.
	bool note = false; // A usual text in one or two lines.

	FullMsgId id;
	Fn<void()> click;
};

struct ListGroup {
	QString title;
	QString right;
	std::vector<ListItem> items;
	bool tiles = false;
};

// Cards are the same width everywhere, but fit in a narrow window.
[[nodiscard]] int CardWidth(not_null<Ui::BoxContent*> box);

[[nodiscard]] QColor SoftAccent(float64 alpha);
[[nodiscard]] QString PeerTitle(not_null<PeerData*> peer);
[[nodiscard]] QString CountText(int count, const QString &one);

class List final : public Ui::RpWidget {
public:
	List(QWidget *parent, not_null<Main::Session*> session);
	~List();

	void setSidePadding(int padding);
	void setPlaceholder(const QString &title, const QString &about);

	// The matched letters of the words are highlighted.
	void setGroups(
		std::vector<ListGroup> groups,
		const QStringList &words = {},
		bool appear = false);
	[[nodiscard]] int count() const;

	// From the keyboard.
	void choose(int index);
	void move(int delta);
	bool activate();

	void setEnsureVisible(Fn<void(int top, int bottom)> callback) {
		_ensureVisible = std::move(callback);
	}
	void setNearEnd(Fn<void()> callback) {
		_nearEnd = std::move(callback);
	}
	void setMenu(Fn<void(FullMsgId, QPoint)> callback) {
		_menu = std::move(callback);
	}

protected:
	int resizeGetHeight(int newWidth) override;
	void visibleTopBottomUpdated(int top, int bottom) override;
	void paintEvent(QPaintEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;
	void contextMenuEvent(QContextMenuEvent *e) override;
	void leaveEventHook(QEvent *e) override;

private:
	struct Cell;
	struct Header;

	[[nodiscard]] int cellAt(QPoint position) const;
	void setSelected(int index, bool scroll);
	void release(int from, int till);
	[[nodiscard]] Ui::Text::String prepare(
		const QString &text,
		const style::TextStyle &st) const;
	void paintRow(Painter &p, Cell &cell, bool selected);
	void paintTile(Painter &p, Cell &cell);
	bool paintPicture(Painter &p, Cell &cell, QRect rect, int radius);

	const not_null<Main::Session*> _session;
	std::vector<Cell> _cells;
	std::vector<Header> _headers;
	QStringList _words;
	QString _emptyTitle;
	QString _emptyAbout;
	int _side = 0;
	int _visibleTop = 0;
	int _visibleBottom = 0;
	int _selected = -1;
	int _pressed = -1;
	bool _keepSelected = false;
	QPoint _lastMouse;
	crl::time _paintStarted = 0;
	Ui::HoverGlide _glide;
	Ui::Animations::Simple _appear;
	Fn<void(int, int)> _ensureVisible;
	Fn<void()> _nearEnd;
	Fn<void(FullMsgId, QPoint)> _menu;

};

// A small button with only a text.
class TextPill final : public Ui::AbstractButton {
public:
	enum class Look {
		Quiet,
		Soft,
		Full,
	};
	TextPill(QWidget *parent, const QString &text, Look look);

	void setText(const QString &text);

private:
	void paintEvent(QPaintEvent *e) override;
	void onStateChanged(State was, StateChangeSource source) override;

	QString _text;
	const Look _look = Look::Quiet;
	Ui::Animations::Simple _over;

};

} // namespace Ayra
