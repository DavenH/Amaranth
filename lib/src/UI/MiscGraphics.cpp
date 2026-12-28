#include "MiscGraphics.h"
#include "Presentation/SelectionCursorPresentation.h"

#include <App/SingletonRepo.h>
#include <Definitions.h>
#include <UI/Presentation/IconButtonPresentation.h>
#include <UI/Presentation/JustifiedTextPresentation.h>
#include <UI/Presentation/PointOverlayPresentation.h>
#include <Util/Util.h>
#include "../Binary/Images.h"
#include "../Binary/Silkscreen.h"
#include "../Util/NumberUtils.h"
#include "../Util/CommonEnums.h"
#include "../App/AppConstants.h"

MiscGraphics::MiscGraphics(SingletonRepo* repo) : SingletonAccessor(repo, "MiscGraphics") {
}

void MiscGraphics::ensureIconsLoaded() {
    if (! icons.isNull()) {
        return;
    }

    icons = PNGImageFormat::loadFrom(Images::icons_png, Images::icons_pngSize);
    DBG("Icons loaded");
    jassert(! icons.isNull());
}

void MiscGraphics::init() {
    ensureIconsLoaded();

    powerIcon = getIcon(5, 5);
    powerIcon.duplicateIfShared();

    cursors.add(new MouseCursor(createCursor(PencilCursor)));
    cursors.add(new MouseCursor(createCursor(PencilEditCursor)));
    cursors.add(new MouseCursor(createCursor(CrossCursor)));
    cursors.add(new MouseCursor(createCursor(CrossAddCursor)));
    cursors.add(new MouseCursor(createCursor(CrossSubCursor)));
    cursors.add(new MouseCursor(createCursor(NotApplicableCursor)));

    // MemoryInputStream fontStream(Silkscreen::output, Silkscreen::outputSize, false);
    // auto typeface = Typeface::createSystemTypefaceFor(Silkscreen::output, Silkscreen::outputSize);
    // silkscreen = new Font(FontOptions(typeface));

    String fontface = getStrConstant(FontFace);
    const float mediumHeight = PointOverlayPresentation::fontStyle(ScaleSizes::ScaleMed).height;
    const float largeHeight = PointOverlayPresentation::fontStyle(ScaleSizes::ScaleLarge).height;

    silkscreen = new Font(FontOptions(fontface, 9.f, Font::plain));
    verdana12 = new Font(FontOptions(fontface, mediumHeight, Font::plain));
    verdana16 = new Font(FontOptions(fontface, largeHeight, Font::plain));
    silkscreen->setHeight(PointOverlayPresentation::fontStyle(ScaleSizes::ScaleSmall).height);

    using IconButtonPresentation::EffectKind;
    for (const auto kind : { EffectKind::Hover, EffectKind::Pressed, EffectKind::Pending }) {
        const auto style = IconButtonPresentation::effectStyle(kind);
        iconButtonGlow(kind).setGlowProperties(style.radius, style.colour);
    }
    const auto style = IconButtonPresentation::effectStyle(EffectKind::Shadow);
    shadow.setShadowProperties(DropShadow(style.colour, int(style.radius), style.offset));
    insetUp.setShadowProperties(DropShadow(Colours::black, 1.f, Point(-1, -1)));

    fonts.add(silkscreen);
    fonts.add(verdana12);
    fonts.add(verdana16);
}

void MiscGraphics::drawCorneredRectangle(Graphics& g, const Rectangle<int>& r, int cornerSize) {
    Path path;
    if(cornerSize) {
        path.addRoundedRectangle(r.getX(), r.getY(), r.getWidth(), r.getHeight(), cornerSize);
    } else {
        path.addRectangle(r);
    }

    g.strokePath(path, PathStrokeType(1.f), AffineTransform::translation(0.5f, 0.5f));
}

const MouseCursor& MiscGraphics::getCursor(int cursor) const {
    if(NumberUtils::within<int>(cursor, 0, NudgeCursorHorz)) {
        return *cursors[cursor];
    }

    if(extension != nullptr) {
        return extension->getCursor(cursor);
    }

    return *cursors[CrossCursor];
}

GlowEffect& MiscGraphics::iconButtonGlow(IconButtonPresentation::EffectKind kind) {
    using IconButtonPresentation::EffectKind;
    switch (kind) {
        case EffectKind::Hover:   return redGlow;
        case EffectKind::Pressed: return yllwGlow;
        case EffectKind::Pending: return blueGlow;
        default:
            jassertfalse;
            return blueGlow;
    }
}

void MiscGraphics::applyIconButtonEffect(Graphics& g, Image image, const IconButtonPresentation::Effect& effect) {
    using IconButtonPresentation::EffectKind;
    if (effect.kind == EffectKind::None) {
        return;
    }
    if (effect.kind == EffectKind::Shadow) {
        shadow.applyEffect(image, g, 1.f, effect.opacity);
    } else {
        iconButtonGlow(effect.kind).applyEffect(image, g, 1.f, effect.opacity);
    }
}

void MiscGraphics::drawShadowedText(Graphics& g, const String& text, int x, int y, const Font& font, float alpha) {
    JustifiedTextPresentation::paint(g, text, { x, y }, font, JustifiedTextPresentation::style(alpha));
}

Font* MiscGraphics::getAppropriateFont(int scaleSize) {
    const auto style = PointOverlayPresentation::fontStyle(scaleSize);
    if (!style.standardSize && extension != nullptr) {
        return extension->getAppropriateFont(scaleSize);
    }

    switch (style.kind) {
        case PointOverlayPresentation::FontKind::Caption: return silkscreen;
        case PointOverlayPresentation::FontKind::Medium:  return verdana12;
        case PointOverlayPresentation::FontKind::Large:   return verdana16;
    }
    return silkscreen;
}

Image& MiscGraphics::getImage(int imageEnum) {
    using namespace AppImages;

    if (imageEnum == iconsImg) {
        return icons;
    }

    if(extension != nullptr) {
        return extension->getImage(imageEnum);
    }
    throw std::out_of_range("MiscGraphics::getImage()");
}


void MiscGraphics::addPulloutIcon(Image& image, bool horz) {
    Graphics g(image);

    g.setOpacity(1.f);
    g.drawImageAt(getIcon(0, 0), 24, 24, true);
}

Image MiscGraphics::getIcon(int x, int y) const {
    const_cast<MiscGraphics*>(this)->ensureIconsLoaded();
    return icons.getClippedImage(Rectangle<int>(x * 24, y * 24, 24, 24));
}

MouseCursor MiscGraphics::createCursor(CursorType type) {
    static const Image cursorIcons = PNGImageFormat::loadFrom(
            Images::icons_png, Images::icons_pngSize);
    int x = 0;
    int y = 2;
    Point<int> hotspot;
    switch (type) {
        case PencilCursor:
        case PencilEditCursor:
        case CrossCursor:
        case CrossAddCursor:
        case CrossSubCursor:
        case NotApplicableCursor: {
            using Kind = SelectionCursorPresentation::Kind;
            const auto kind = type == PencilCursor ? Kind::Pencil : type == PencilEditCursor ? Kind::PencilEdit
                    : type == CrossCursor ? Kind::Cross : type == CrossAddCursor ? Kind::BoxAdd
                    : type == CrossSubCursor ? Kind::BoxSubtract : Kind::NotApplicable;
            const auto descriptor = *SelectionCursorPresentation::sprite(kind);
            return { cursorIcons.getClippedImage(descriptor.atlas), descriptor.hotspot.x, descriptor.hotspot.y };
        }
        default:                  break;
    }
    return {
        cursorIcons.getClippedImage(Rectangle<int>(x * 24, y * 24, 24, 24)),
        hotspot.x,
        hotspot.y
    };
}

void MiscGraphics::drawPowerSymbol(Graphics& g, Rectangle<int> bounds) const {
    g.drawImageWithin(powerIcon, bounds.getX(), bounds.getY(), bounds.getWidth(),
                      bounds.getHeight(), RectanglePlacement::centred);
}

void MiscGraphics::drawJustifiedText(Graphics& g, const String& text, const Rectangle<int>& rect,
                                     bool above, Component* parent) {
    const auto position = JustifiedTextPresentation::baseline(rect,
            roundToInt(Util::getStringWidth(*silkscreen, text)), above,
            parent != nullptr ? std::optional<Rectangle<int>>(parent->getBounds()) : std::nullopt);
    drawShadowedText(g, text, position.x, position.y, *silkscreen);
}

void MiscGraphics::drawJustifiedText(Graphics& g, const String& text,
                                     Component& topLeft, Component& botRight,
                                     bool above, Component* parent) {
    drawJustifiedText(g, text,
                      Rectangle(topLeft.getBounds().getTopLeft(), botRight.getBounds().getBottomRight()),
                      above, parent);
}
