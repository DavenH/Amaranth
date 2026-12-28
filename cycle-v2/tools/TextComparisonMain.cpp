#include <fontconfig/fontconfig.h>
#include <pango/pangocairo.h>
#include <pango/pangofc-font.h>
#include <pango/pangofc-fontmap.h>


#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>

#include "JuceHeader.h"

namespace {

using Object = juce::DynamicObject;
using CairoSurface = std::unique_ptr<cairo_surface_t, decltype(&cairo_surface_destroy)>;
using CairoContext = std::unique_ptr<cairo_t, decltype(&cairo_destroy)>;
using CairoOptions = std::unique_ptr<cairo_font_options_t, decltype(&cairo_font_options_destroy)>;
using FontConfig = std::unique_ptr<FcConfig, decltype(&FcConfigDestroy)>;
using FontPattern = std::unique_ptr<FcPattern, decltype(&FcPatternDestroy)>;
using FontDescription = std::unique_ptr<PangoFontDescription, decltype(&pango_font_description_free)>;

struct GObjectDeleter {
    void operator()(void* object) const { g_object_unref(object); }
};

template<class T>
using GObjectPtr = std::unique_ptr<T, GObjectDeleter>;

constexpr juce::uint32 background = 0xff181818;
constexpr juce::uint32 foreground = 0xffe8e8e8;

void require(bool condition, const juce::String& message) {
    if (!condition) {
        throw std::runtime_error(message.toStdString());
    }
}

juce::String canonicalPath(const juce::String& path) {
    return std::filesystem::canonical(path.toStdString()).string();
}

juce::String stringProperty(const juce::var& value, const char* key) {
    const auto text = value[key].toString();
    require(text.isNotEmpty(), juce::String("Missing property: ") + key);
    return text;
}

void writePng(const juce::Image& image, const juce::File& file) {
    juce::FileOutputStream stream(file);
    require(stream.openedOk(), "Cannot open " + file.getFullPathName());
    stream.setPosition(0);
    stream.truncate();
    require(juce::PNGImageFormat().writeImageToStream(image, stream), "Cannot write PNG");
}

juce::Font loadJuceFont(const juce::File& file, float height) {
    juce::MemoryBlock data;
    require(file.loadFileAsData(data), "Cannot read font " + file.getFullPathName());
    const auto face = juce::Typeface::createSystemTypefaceFor(data.getData(), data.getSize());
    require(face != nullptr, "JUCE cannot load font");
    return juce::Font(juce::FontOptions(face).withHeight(height));
}

float capHeight(const juce::Font& font) {
    juce::GlyphArrangement glyphs;
    glyphs.addLineOfText(font, "H", 0.f, 0.f);
    juce::Path path;
    glyphs.createPath(path);
    return path.getBounds().getHeight();
}

juce::Image renderJuce(const juce::Font& font, const juce::String& text,
        int width, int height, float x, float baseline, bool cached) {
    juce::Image image(juce::Image::ARGB, width, height, true);
    juce::Graphics graphics(image);
    graphics.fillAll(juce::Colour(background));
    juce::Image layer(juce::Image::ARGB, width, height, true);
    juce::Graphics layerGraphics(layer);
    auto& target = cached ? layerGraphics : graphics;
    target.setColour(juce::Colour(foreground));
    juce::GlyphArrangement glyphs;
    glyphs.addLineOfText(font, text, x, baseline);
    glyphs.draw(target);
    if (cached) {
        graphics.drawImageAt(layer, 0, 0);
    }
    return image;
}

FontDescription descriptionForFile(const juce::File& file) {
    int count = 0;
    FontPattern pattern(FcFreeTypeQuery(
            reinterpret_cast<const FcChar8*>(file.getFullPathName().toRawUTF8()),
            0, nullptr, &count), FcPatternDestroy);
    require(pattern != nullptr && count == 1, "Use a single-face font file");
    FcChar8* family = nullptr;
    int weight = FC_WEIGHT_REGULAR;
    int slant = FC_SLANT_ROMAN;
    require(FcPatternGetString(pattern.get(), FC_FAMILY, 0, &family) == FcResultMatch,
            "Font has no family name");
    FcPatternGetInteger(pattern.get(), FC_WEIGHT, 0, &weight);
    FcPatternGetInteger(pattern.get(), FC_SLANT, 0, &slant);
    FontDescription description(pango_font_description_new(), pango_font_description_free);
    pango_font_description_set_family(description.get(), reinterpret_cast<const char*>(family));
    pango_font_description_set_weight(description.get(), static_cast<PangoWeight>(FcWeightToOpenType(weight)));
    pango_font_description_set_style(description.get(), slant == FC_SLANT_ROMAN
            ? PANGO_STYLE_NORMAL : slant == FC_SLANT_ITALIC ? PANGO_STYLE_ITALIC : PANGO_STYLE_OBLIQUE);
    return description;
}

class PangoRenderer {
public:
    explicit PangoRenderer(const juce::File& fontFile) :
            config      (FcConfigCreate(), FcConfigDestroy)
        ,   fontMap     (pango_cairo_font_map_new())
        ,   context     (pango_font_map_create_context(fontMap.get()))
        ,   description (descriptionForFile(fontFile)) {
        require(FcConfigAppFontAddFile(config.get(), reinterpret_cast<const FcChar8*>(
                fontFile.getFullPathName().toRawUTF8())), "Fontconfig cannot register font");
        require(FcConfigBuildFonts(config.get()), "Fontconfig cannot build private font set");
        pango_fc_font_map_set_config(PANGO_FC_FONT_MAP(fontMap.get()), config.get());
        pango_context_set_language(context.get(), pango_language_from_string("en"));
        pango_cairo_context_set_resolution(context.get(), 96.0);
    }

    double matchCapHeight(double target) {
        setOptions(CAIRO_ANTIALIAS_GRAY, CAIRO_HINT_STYLE_NONE);
        setSize(100.0);
        const auto font = loadFont();
        auto* scaled = pango_cairo_font_get_scaled_font(PANGO_CAIRO_FONT(font.get()));
        cairo_text_extents_t extents {};
        cairo_scaled_font_text_extents(scaled, "H", &extents);
        require(extents.height > 0.0, "Cannot measure Pango cap height");
        return target * 100.0 / extents.height;
    }

    juce::String resolvedFile(double size) {
        setSize(size);
        const auto font = loadFont();
        auto* pattern = PANGO_FC_FONT(font.get())->font_pattern;
        FcChar8* file = nullptr;
        int index = -1;
        require(FcPatternGetString(pattern, FC_FILE, 0, &file) == FcResultMatch,
                "Pango did not report a font file");
        require(FcPatternGetInteger(pattern, FC_INDEX, 0, &index) == FcResultMatch && index == 0,
                "Pango selected an unexpected face index");
        return canonicalPath(reinterpret_cast<const char*>(file));
    }

    double measuredCapHeight(double size) {
        setOptions(CAIRO_ANTIALIAS_GRAY, CAIRO_HINT_STYLE_NONE);
        setSize(size);
        const auto font = loadFont();
        cairo_text_extents_t extents {};
        cairo_scaled_font_text_extents(
                pango_cairo_font_get_scaled_font(PANGO_CAIRO_FONT(font.get())), "H", &extents);
        return extents.height;
    }

    void render(const juce::File& output, const juce::String& text, double size,
            int width, int height, double x, double baseline, bool lcd) {
        CairoSurface surface(cairo_image_surface_create(CAIRO_FORMAT_RGB24, width, height), cairo_surface_destroy);
        CairoContext cairo(cairo_create(surface.get()), cairo_destroy);
        cairo_set_source_rgb(cairo.get(), 24.0 / 255.0, 24.0 / 255.0, 24.0 / 255.0);
        cairo_paint(cairo.get());
        setOptions(lcd ? CAIRO_ANTIALIAS_SUBPIXEL : CAIRO_ANTIALIAS_GRAY, CAIRO_HINT_STYLE_SLIGHT);
        setSize(size);
        GObjectPtr<PangoLayout> layout(pango_layout_new(context.get()));
        pango_layout_set_font_description(layout.get(), description.get());
        pango_layout_set_text(layout.get(), text.toRawUTF8(), -1);
        require(pango_layout_get_unknown_glyphs_count(layout.get()) == 0,
                "Font does not cover the sample text");
        cairo_set_source_rgb(cairo.get(), 232.0 / 255.0, 232.0 / 255.0, 232.0 / 255.0);
        cairo_move_to(cairo.get(), x, baseline - pango_layout_get_baseline(layout.get()) / (double) PANGO_SCALE);
        pango_cairo_show_layout(cairo.get(), layout.get());
        require(cairo_status(cairo.get()) == CAIRO_STATUS_SUCCESS, "Cairo rendering failed");
        require(cairo_surface_write_to_png(surface.get(), output.getFullPathName().toRawUTF8())
                == CAIRO_STATUS_SUCCESS, "Cannot write Cairo PNG");
    }

private:
    void setOptions(cairo_antialias_t antialias, cairo_hint_style_t hinting) {
        CairoOptions options(cairo_font_options_create(), cairo_font_options_destroy);
        cairo_font_options_set_antialias(options.get(), antialias);
        cairo_font_options_set_subpixel_order(options.get(), CAIRO_SUBPIXEL_ORDER_RGB);
        cairo_font_options_set_hint_style(options.get(), hinting);
        cairo_font_options_set_hint_metrics(options.get(), CAIRO_HINT_METRICS_OFF);
        pango_cairo_context_set_font_options(context.get(), options.get());
    }

    void setSize(double size) {
        pango_font_description_set_absolute_size(description.get(), size * PANGO_SCALE);
    }

    GObjectPtr<PangoFont> loadFont() {
        GObjectPtr<PangoFont> font(pango_font_map_load_font(fontMap.get(), context.get(), description.get()));
        require(font != nullptr, "Pango could not load font");
        return font;
    }

    FontConfig config;
    GObjectPtr<PangoFontMap> fontMap;
    GObjectPtr<PangoContext> context;
    FontDescription description;
};

juce::var renderSample(const juce::var& sample, const juce::File& output) {
    const auto id = stringProperty(sample, "id");
    require(id.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_."), "Invalid sample id");
    const auto text = stringProperty(sample, "text");
    const juce::File fontFile(canonicalPath(stringProperty(sample, "fontFile")));
    const double height = sample["height"];
    const double scale = sample["scale"];
    const double phase = sample["phase"];
    const int width = sample["width"];
    const int imageHeight = sample["heightPixels"];
    require(height >= 5 && height <= 100 && (scale == 1 || scale == 2)
            && (phase == 0 || phase == 0.5) && width > 0 && width <= 4096
            && imageHeight > 0 && imageHeight <= 512, "Invalid sample dimensions");
    const auto font = loadJuceFont(fontFile, (float) (height * scale));
    const auto logicalFont = loadJuceFont(fontFile, (float) height);
    PangoRenderer pango(fontFile);
    const double pangoSize = pango.matchCapHeight(capHeight(logicalFont)) * scale;
    const auto resolved = pango.resolvedFile(pangoSize);
    require(resolved == fontFile.getFullPathName(), "Pango substituted another font file");
    const float x = (float) ((12.0 + phase) * scale);
    const float baseline = (float) ((30.0 + phase) * scale);
    auto* images = new Object();
    for (bool cached : { false, true }) {
        const auto name = id + (cached ? "-juce-cached.png" : "-juce-direct.png");
        writePng(renderJuce(font, text, width, imageHeight, x, baseline, cached), output.getChildFile(name));
        images->setProperty(cached ? "juceCached" : "juceDirect", name);
    }
    for (bool lcd : { false, true }) {
        const auto name = id + (lcd ? "-pango-lcd.png" : "-pango-gray.png");
        pango.render(output.getChildFile(name), text, pangoSize, width, imageHeight, x, baseline, lcd);
        images->setProperty(lcd ? "pangoLcd" : "pangoGray", name);
    }
    juce::var result = sample.clone();
    auto* object = result.getDynamicObject();
    object->setProperty("juceHeight", height);
    object->setProperty("pangoPixelSize", pangoSize);
    object->setProperty("juceCapHeight", capHeight(font));
    object->setProperty("pangoCapHeight", pango.measuredCapHeight(pangoSize));
    object->setProperty("renderedFontFile", resolved);
    object->setProperty("baseline", baseline);
    object->setProperty("x", x);
    object->setProperty("images", juce::var(images));
    return result;
}

} // namespace

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI juce;
    try {
        require(argc == 3, "Usage: CycleV2TextComparison request.json output-directory");
        const auto requestFile = juce::File::getCurrentWorkingDirectory().getChildFile(argv[1]);
        const auto output = juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]);
        const auto request = juce::JSON::parse(requestFile);
        const auto* samples = request["samples"].getArray();
        require(samples != nullptr && !samples->isEmpty(), "Request has no samples");
        require(output.createDirectory().wasOk(), "Cannot create output directory");
        juce::Array<juce::var> results;
        for (const auto& sample : *samples) {
            results.add(renderSample(sample, output));
        }
        auto* versions = new Object();
        versions->setProperty("juce", juce::SystemStats::getJUCEVersion());
        versions->setProperty("pango", pango_version_string());
        versions->setProperty("cairo", cairo_version_string());
        auto* report = new Object();
        report->setProperty("versions", juce::var(versions));
        report->setProperty("samples", results);
        report->setProperty("hinting", "slight; hint metrics off; RGB horizontal LCD; opaque final background");
        require(output.getChildFile("results.json").replaceWithText(juce::JSON::toString(juce::var(report))),
                "Cannot write results.json");
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
