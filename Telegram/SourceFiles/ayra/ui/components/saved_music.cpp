// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "ayra/ui/components/saved_music.h"

#include "ayra/ui/utils/color_utils.h"
#include "ayra/ui/utils/itunes_search.h"
#include "ayra/ui/utils/palette.h"
#include "ayra/utils/telegram_helpers.h"
#include "ayra/ayra_settings.h"
#include "data/data_document.h"
#include "data/data_document_media.h"
#include "data/data_file_origin.h"
#include "data/data_peer.h"
#include "data/data_saved_music.h"
#include "data/data_session.h"
#include "history/history_item.h"
#include "info/profile/info_profile_music_button.h"
#include "info/saved/info_saved_music_widget.h"
#include "info/info_controller.h"
#include "info/info_memento.h"
#include "lang_auto.h"
#include "main/main_session.h"
#include "main/main_session_settings.h"
#include "ui/image/image.h"
#include "ui/text/format_song_document_name.h"
#include "ui/widgets/labels.h"
#include "ui/widgets/popup_menu.h"
#include "ui/wrap/slide_wrap.h"
#include "ui/wrap/vertical_layout.h"
#include "ui/painter.h"
#include "ui/ui_utility.h"
#include "window/themes/window_theme.h"

#include "styles/palette.h"
#include "styles/style_info.h"
#include "styles/style_menu_icons.h"
#include "styles/style_widgets.h"

#include <QtGui/QPainterPath>
#include <QSvgRenderer>

#include <mutex>

namespace Info::Profile {
namespace {

constexpr auto kShowDuration = 250;

const auto kPerformerColor = QColor(255, 255, 255, 153); // white 60%

struct Cover {
	QPixmap pixToDraw;
	QPixmap pixToBg;
	bool noCover = false;
};

[[nodiscard]] int CoverSize() {
	const auto &font = st::infoMusicButtonTitle.style.font;
	const auto skip = st::normalFont->spacew / 2;
	return font->height + skip + font->height;
}

// AyraGram: the song is a rounded banner inside of the first card.
[[nodiscard]] QMargins BannerMargins() {
	return {
		style::ConvertScale(8),
		style::ConvertScale(8),
		style::ConvertScale(8),
		style::ConvertScale(4),
	};
}

[[nodiscard]] int BannerRadius() {
	return style::ConvertScale(10);
}

[[nodiscard]] QRgb AdjustHsl(
		QRgb color,
		float luminance,
		float saturation = -1.0f) {
	auto hsl = AyraToasts::ColorUtils::ColorToHSL(color);

	if (saturation > 0.0f) {
		hsl[1] = std::min(hsl[1] * saturation, 1.0f);
	}

	hsl[2] = std::min(hsl[2] * luminance, 1.0f);

	return AyraToasts::ColorUtils::HSLToRGB(hsl);
}

[[nodiscard]] QRgb BlendARGB(QRgb color1, QRgb color2, float ratio) {
	const auto inverseRatio = 1.0f - ratio;
	const auto blend = [&](int a, int b) {
		return int(a * inverseRatio + b * ratio);
	};
	return qRgba(
		blend(qRed(color1), qRed(color2)),
		blend(qGreen(color1), qGreen(color2)),
		blend(qBlue(color1), qBlue(color2)),
		blend(qAlpha(color1), qAlpha(color2)));
}

[[nodiscard]] QColor GetNoCoverBgColor(std::optional<QColor> overrideBg) {
	if (overrideBg) {
		return Ui::BlendColors(
			*overrideBg,
			Qt::black,
			st::infoProfileTopBarActionButtonBgOpacity);
	}

	return st::shadowFg->c;
}

[[nodiscard]] QPixmap MakeNoCoverImage(const QSize &size) {
	static auto mutex = std::mutex();
	static auto result = QPixmap();
	static auto resultTheme = Window::Theme::Background()->id();

	const auto lock = std::lock_guard(mutex);
	const auto theme = Window::Theme::Background()->id();
	if (!result.isNull()
		&& result.size() == size
		&& resultTheme == theme) {
		return result;
	}
	resultTheme = theme;

	auto image = QImage(size, QImage::Format_ARGB32);
	{
		auto p = Painter(&image);
		auto hq = PainterHighQualityEnabler(p);

		const auto bgColor = Window::Theme::IsNightMode()
			? st::windowBoldFg->c.darker()
			: st::windowBoldFg->c.lighter();
		image.fill(bgColor);

		auto svgIcon = QSvgRenderer(u":/gui/icons/ayra/nocover.svg"_q);
		p.setPen(st::windowBoldFg->p);
		svgIcon.render(&p, QRect(QPoint(), size));
	}
	const auto img = Image(std::move(image));
	result = img.pix(size, Images::PrepareArgs{
		.options = Images::Option::RoundSmall,
	});
	return result;
}

[[nodiscard]] Cover GetCurrentCover(
		const std::shared_ptr<Data::DocumentMedia> &dataMedia,
		const QSize &size) {
	const auto normal = dataMedia ? dataMedia->thumbnail() : nullptr;
	if (!normal) {
		return {
			.pixToDraw = MakeNoCoverImage(size),
			.pixToBg = MakeNoCoverImage(size),
			.noCover = true,
		};
	}

	const auto scaled = normal->size().scaled(
		size * style::DevicePixelRatio(),
		Qt::KeepAspectRatioByExpanding);
	const auto args = Images::PrepareArgs{
		.options = Images::Option::RoundSmall,
		.outer = size,
	};
	return {
		.pixToDraw = normal->pixNoCache(scaled, args),
		.pixToBg = normal->pixNoCache(),
		.noCover = false,
	};
}

[[nodiscard]] std::optional<QRgb> ExtractColorFromCover(
		const QPixmap &cover) {
	const auto palette = AyraToasts::Palette::From(cover).generate();

	auto swatch = palette.darkVibrantSwatch();
	if (!swatch) {
		swatch = palette.mutedSwatch();
	}
	if (!swatch) {
		swatch = palette.darkMutedSwatch();
	}
	if (!swatch) {
		swatch = palette.dominantSwatch();
	}

	if (!swatch) {
		return std::nullopt;
	}

	const auto extractedColor = swatch->rgb();

	constexpr auto whiteColor = qRgb(255, 255, 255);
	const auto contrast = AyraToasts::ColorUtils::CalculateContrast(
		whiteColor,
		extractedColor);

	auto adjustedColor = extractedColor;
	if (contrast > 15.0f) {
		adjustedColor = AdjustHsl(extractedColor, 2.0f);
	} else if (contrast < 10.0f) {
		adjustedColor = AdjustHsl(extractedColor, 0.5f);
	}

	const auto adjustedContrast = AyraToasts::ColorUtils::CalculateContrast(
		whiteColor,
		adjustedColor);
	if (adjustedContrast < 3.0f) {
		adjustedColor = BlendARGB(adjustedColor, qRgb(0, 0, 0), 0.3f);
	}

	return adjustedColor;
}

} // namespace

AyraMusicButton::AyraMusicButton(
	QWidget *parent,
	MusicButtonData data,
	std::optional<QColor> overrideBg,
	Fn<void()> handler)
: RippleButton(parent, st::infoMusicButtonRipple)
, _performer(std::make_unique<Ui::FlatLabel>(
	this,
	data.performer,
	st::infoMusicButtonPerformer))
, _title(std::make_unique<Ui::FlatLabel>(
	this,
	data.title,
	st::infoMusicButtonTitle))
, _mediaView(data.mediaView)
, _performerText(data.performer)
, _titleText(data.title)
, _overrideBg(overrideBg) {
	rpl::combine(
		_title->naturalWidthValue(),
		_performer->naturalWidthValue()
	) | rpl::on_next([=] {
		resizeToWidth(widthNoMargins());
	}, lifetime());

	_title->setAttribute(Qt::WA_TransparentForMouseEvents);
	_performer->setAttribute(Qt::WA_TransparentForMouseEvents);

	downloadAndMakeCover(data.msgId);

	setClickedCallback(std::move(handler));
}

AyraMusicButton::~AyraMusicButton() = default;

void AyraMusicButton::updateData(MusicButtonData data) {
	_performer->setText(data.performer);
	_title->setText(data.title);
	_performerText = data.performer;
	_titleText = data.title;
	_mediaView = data.mediaView;
	downloadAndMakeCover(data.msgId);

	resizeToWidth(widthNoMargins());
}

void AyraMusicButton::downloadAndMakeCover(FullMsgId msgId) {
	if (_mediaView
		&& _mediaView->owner()->isSongWithCover()
		&& !_mediaView->thumbnail()) {
		const auto document = _mediaView->owner();
		const auto settings = &document->session().settings().autoDownload();
		// Data::AutoDownload::Type::Music always returns false
		if (settings->shouldDownload(
				Data::AutoDownload::Source::User,
				Data::AutoDownload::Type::File,
				document->size)) {
			_mediaView->thumbnailWanted(Data::FileOrigin(msgId));
			document->owner().session().downloaderTaskFinished(
			) | rpl::take_while([=] {
				if (_mediaView->thumbnail()) {
					makeCover();
				}
				return !_mediaView->thumbnail();
			}) | rpl::start(lifetime());
			return;
		}
	}

	makeCover();
}

void AyraMusicButton::makeCover() {
	const auto weak = base::make_weak(this);
	const auto mediaView = _mediaView;
	const auto performerText = _performerText;
	const auto titleText = _titleText;
	const auto overrideBg = _overrideBg;
	crl::async([=] {
		const auto &settings = AyraSettings::getInstance();
		const auto size = CoverSize();

		auto cover = GetCurrentCover(mediaView, QSize(size, size));

		if (cover.noCover && !settings.reduceNetworkActivity()) {
			const auto pix = AyraToasts::Itunes::FetchCover(
				performerText,
				titleText,
				size);
			if (!pix.isNull()) {
				const auto img = Image(pix.toImage());
				const auto args = Images::PrepareArgs{
					.options = Images::Option::RoundSmall,
					.outer = QSize(size, size),
				};
				cover.pixToDraw = img.pix(QSize(size, size), args);
				cover.pixToBg = pix;
				cover.noCover = false;
			}
		}

		auto bgColor = QColor();
		if (cover.noCover || !settings.adaptiveCoverColor()) {
			bgColor = GetNoCoverBgColor(overrideBg);
		} else if (const auto color = ExtractColorFromCover(cover.pixToBg)) {
			bgColor = QColor::fromRgb(*color);
		} else {
			// example: fully black image
			cover.noCover = true;
			bgColor = GetNoCoverBgColor(overrideBg);
		}

		crl::on_main([=, cover = std::move(cover)] {
			const auto strong = weak.get();
			if (!strong) {
				return;
			}

			strong->_currentCover = ResultCover{
				.pix = cover.pixToDraw,
				.bg = bgColor,
				.noCover = cover.noCover,
			};

			const auto adaptive = !cover.noCover
				&& AyraSettings::getInstance().adaptiveCoverColor()
				&& !cover.pixToDraw.isNull();
			if (adaptive) {
				strong->_title->setTextColorOverride(Qt::white);
				strong->_performer->setTextColorOverride(kPerformerColor);
			} else {
				const auto fg = overrideBg
					? st::groupCallMembersFg->c
					: st::windowBoldFg->c;
				strong->_title->setTextColorOverride(fg);
				strong->_performer->setTextColorOverride(fg);
			}

			strong->repaint();
			strong->_title->repaint();
			strong->_performer->repaint();

			strong->_onReady.fire({});
		});
	});
}

void AyraMusicButton::paintEvent(QPaintEvent *e) {
	if (!_currentCover) {
		return;
	}

	auto p = Painter(this);

	const auto size = CoverSize();

	const auto &settings = AyraSettings::getInstance();
	const auto &cover = *_currentCover;
	const auto banner = rect().marginsRemoved(BannerMargins());
	const auto radius = BannerRadius();
	const auto fill = [&](const QBrush &brush) {
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush(brush);
		p.drawRoundedRect(banner, radius, radius);
	};
	if (cover.noCover || !settings.adaptiveCoverColor()) {
		fill(cover.bg);
		auto path = QPainterPath();
		path.addRoundedRect(banner, radius, radius);
		p.setClipPath(path);
		paintRipple(p, QPoint());
		p.setClipping(false);
	} else {
		auto gradient = QRadialGradient(
			banner.topRight(),
			banner.width() * 2.0);
		gradient.setColorAt(0, cover.bg);
		gradient.setColorAt(
			1,
			QColor::fromRgb(AdjustHsl(cover.bg.rgb(), 1.5f)));
		fill(gradient);
	}

	if (!cover.pix.isNull()) {
		auto hq = PainterHighQualityEnabler(p);
		const auto coverRect = QRect(
			banner.x() + st::infoMusicButtonPadding.left(),
			banner.y() + st::infoMusicButtonPadding.top(),
			size,
			size);
		p.drawPixmap(coverRect, cover.pix);
	}
}

int AyraMusicButton::resizeGetHeight(int newWidth) {
	const auto padding = st::infoMusicButtonPadding;
	const auto &font = st::infoMusicButtonTitle.style.font;

	const auto margins = BannerMargins();
	const auto top = margins.top() + padding.top();
	const auto skip = st::normalFont->spacew / 2;

	const auto coverSize = CoverSize();
	const auto textLeft = margins.left()
		+ padding.left()
		+ coverSize + padding.left();

	const auto available = newWidth
		- textLeft
		- padding.right()
		- margins.right();
	_title->resizeToNaturalWidth(available);
	_title->moveToLeft(textLeft, top);
	_performer->resizeToNaturalWidth(available);
	_performer->moveToLeft(textLeft, top + font->height + skip);

	return top + coverSize + padding.bottom() + margins.bottom();
}

namespace {

[[nodiscard]] MusicButtonData DocumentMusicButtonData(
		not_null<DocumentData*> document,
		not_null<HistoryItem*> message) {
	const auto name = Ui::Text::FormatSongNameFor(document);

	return {
		.name = name,
		.title = name.composedName().title,
		.performer = name.composedName().performer,
		.msgId = message->fullId(),
		.mediaView = document->createMediaView(),
	};
}

[[nodiscard]] rpl::producer<bool> SetupAyraSavedMusic(
		not_null<Ui::VerticalLayout*> container,
		not_null<Info::Controller*> controller,
		not_null<PeerData*> peer,
		rpl::producer<std::optional<QColor>> topBarColor) {
	const auto hasMusic = container->lifetime().make_state<
		rpl::variable<bool>>(false);
	auto musicValue = Data::SavedMusic::Supported(peer->id)
		? Data::SavedMusicList(
			peer,
			nullptr,
			1
		) | rpl::map([=](const Data::SavedMusicSlice &data) {
			return data.size() ? data[0].get() : nullptr;
		}) | rpl::type_erased
		: rpl::single<HistoryItem*>(nullptr);

	const auto divider = container->add(
		object_ptr<Ui::SlideWrap<Ui::VerticalLayout>>(
			container,
			object_ptr<Ui::VerticalLayout>(container)));

	rpl::combine(
		std::move(musicValue),
		std::move(topBarColor)
	) | rpl::on_next([=](
			HistoryItem *item,
			std::optional<QColor> color) {
		while (divider->entity()->count()) {
			delete divider->entity()->widgetAt(0);
		}
		auto shown = false;
		if (item) {
			if (const auto document = item->media()
					? item->media()->document()
					: nullptr) {
				const auto musicButton = divider->entity()->add(
					object_ptr<Ui::SlideWrap<AyraMusicButton>>(
						divider->entity(),
						object_ptr<AyraMusicButton>(
							divider->entity(),
							DocumentMusicButtonData(document, item),
							color,
							[window = controller, peer] {
								window->showSection(
									Info::Saved::MakeMusic(peer));
							})));

				musicButton->hide(anim::type::instant);
				musicButton->ease = anim::easeOutCubic;
				musicButton->setDuration(kShowDuration);
				musicButton->entity()->setAcceptBoth(true);
				musicButton->entity()->clicks(
				) | rpl::filter([=](Qt::MouseButton mouseButton) {
					return mouseButton == Qt::RightButton;
				}) | rpl::on_next([=] {
					const auto &settings = AyraSettings::getInstance();

					const auto contextMenu = new Ui::PopupMenu(
						nullptr,
						st::popupMenuWithIcons);
					contextMenu->setAttribute(Qt::WA_DeleteOnClose);

					contextMenu->addAction(
						settings.adaptiveCoverColor()
							? tr::ayra_DisableColorfulCover(tr::now)
							: tr::ayra_EnableColorfulCover(tr::now),
						crl::guard(musicButton, [=] {
							auto &instance = AyraSettings::getInstance();
							instance.setAdaptiveCoverColor(
								!instance.adaptiveCoverColor());

							const auto mediaRefreshed = item
								? item->media()
								: nullptr;
							const auto documentRefreshed = mediaRefreshed
								? mediaRefreshed->document()
								: nullptr;
							if (!documentRefreshed) {
								return;
							}
							musicButton->entity()->updateData(
								DocumentMusicButtonData(
									documentRefreshed,
									item));
						}),
						&st::menuIconPalette);

					contextMenu->popup(QCursor::pos());
				}, musicButton->lifetime());

				const auto weak = base::make_weak(musicButton);
				musicButton->entity()->onReady(
				) | rpl::on_next([=] {
					// fix animation glitch
					dispatchToMainThread([=] {
						if (const auto strong = weak.get()) {
							strong->show(anim::type::normal);
						}
					}, st::widgetFadeDuration);
				}, musicButton->lifetime());

				shown = true;
			}
			divider->toggle(true, anim::type::normal);
		}
		*hasMusic = shown;
	}, container->lifetime());
	divider->finishAnimating();

	return hasMusic->value();
}

} // namespace

void AddAyraSavedMusic(
		not_null<Ui::VerticalLayout*> layout,
		not_null<Info::Controller*> controller,
		not_null<PeerData*> peer,
		rpl::producer<std::optional<QColor>> topBarColor) {
	const auto wrap = layout->add(
		object_ptr<Ui::SlideWrap<Ui::VerticalLayout>>(
			layout,
			object_ptr<Ui::VerticalLayout>(layout)));
	wrap->toggleOn(
		SetupAyraSavedMusic(
			wrap->entity(),
			controller,
			peer,
			std::move(topBarColor)),
		anim::type::instant);
}

} // namespace Info::Profile
