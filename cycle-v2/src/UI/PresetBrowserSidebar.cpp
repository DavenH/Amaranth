#include "UI/PresetBrowserSidebar.h"

#include <algorithm>

#include "UI/CanvasChromePalette.h"
#include "UI/SidebarTagCloud.h"

namespace CycleV2 {

using namespace juce;

namespace {

constexpr int rowHeight = 26;
constexpr int inset = 8;
constexpr int editWidth = 26;
constexpr int commonCount = 8;

struct TagGroup {
    StringArray tags;
    Colour colour;
};

const TagGroup groups[] {
        { { "Bass", "Analog", "Acid", "Distorted" }, Colour(0xffab97ed) },
        { { "Lead", "Bright", "Stab" }, Colour(0xffefbd70) },
        { { "Percussion", "Rhythmic", "Metallic" }, Colour(0xffea8e84) },
        { { "Pad", "Texture", "Ambient", "Soft" }, Colour(0xff78bcf1) },
        { { "Keys", "Pluck", "Guitar", "Strings" }, Colour(0xff69c7b4) },
        { { "Brass", "Wind", "Vocal" }, Colour(0xffdf95bc) },
        { {}, CanvasChromePalette::mutedText }
};

int groupFor(const String& tag) {
    for (int i = 0; i < (int) std::size(groups) - 1; ++i) {
        if (groups[i].tags.contains(tag, true)) {
            return i;
        }
    }
    return (int) std::size(groups) - 1;
}

void toggle(StringArray& values, const String& value) {
    const int index = values.indexOf(value);
    if (index < 0) {
        values.add(value);
    } else {
        values.remove(index);
    }
}

}

void PresetBrowserSidebar::setRecords(const std::vector<PresetLibraryRecord>& records) {
    root = {};
    // Keep the last occurrence available for re-assignment during this session.
    for (auto& entry : counts) {
        entry.second = 0;
    }
    for (const auto& record : records) {
        Pack* pack = &root;
        ++pack->count;
        for (const auto& part : StringArray::fromTokens(record.presentation.pack, "/", "")) {
            if (part.isNotEmpty()) {
                pack = &pack->children[part];
                ++pack->count;
            }
        }
        for (const auto& tag : record.presentation.tags) {
            ++counts[tag];
        }
    }
    if (selectedPack.isNotEmpty() && std::none_of(records.begin(), records.end(),
            [this](const auto& record) { return matchesPack(record.presentation.pack); })) {
        selectedPack.clear();
    }
    rebuildRows();
}

void PresetBrowserSidebar::setSelection(const PresetLibraryRecord* record) {
    editable = record != nullptr && record->metadataReady;
    assigned = editable ? record->presentation.tags : StringArray {};
    repaint();
}

bool PresetBrowserSidebar::matchesPack(const String& pack) const {
    return selectedPack.isEmpty() || pack == selectedPack || pack.startsWith(selectedPack + "/");
}

bool PresetBrowserSidebar::matches(const PresetLibraryRecord& record) const {
    return matchesPack(record.presentation.pack)
            && SidebarTagCloud::matchesAll(filters, record.presentation.tags);
}

void PresetBrowserSidebar::appendPacks(const Pack& parent, const String& path, int depth) {
    for (const auto& [name, pack] : parent.children) {
        const auto fullPath = path + name;
        rows.push_back({ Kind::Pack, fullPath, pack.count, jmin(depth, 5) * 12, !pack.children.empty() });
        if (!collapsed.contains(fullPath)) {
            appendPacks(pack, fullPath + "/", depth + 1);
        }
    }
}

void PresetBrowserSidebar::rebuildRows() {
    rows = { { Kind::Heading, "PACKS" }, { Kind::Pack, {}, root.count } };
    appendPacks(root, {}, 0);
    rows.push_back({ Kind::Heading, "TAGS" });
    const auto start = rows.size();
    int hidden = 0;
    for (const auto& [tag, count] : counts) {
        if (count < commonCount && !filters.contains(tag) && counts.size() > 12) {
            ++hidden;
            if (!showMore) {
                continue;
            }
        }
        rows.push_back({ Kind::Tag, tag, count });
    }
    std::stable_sort(rows.begin() + start, rows.end(), [](const Row& a, const Row& b) {
        return groupFor(a.name) < groupFor(b.name);
    });
    if (hidden > 0) {
        rows.push_back({ Kind::More, showMore ? "Fewer tags" : "More tags (" + String(hidden) + ")" });
    }
    setSize(getWidth(), (int) rows.size() * rowHeight + 8);
    repaint();
}

void PresetBrowserSidebar::paint(Graphics& graphics) {
    auto bounds = getLocalBounds().reduced(inset, 0);
    for (const auto& row : rows) {
        auto area = bounds.removeFromTop(rowHeight);
        if (graphics.clipRegionIntersects(area)) {
            paintRow(graphics, row, area, area.contains(hover));
        }
    }
}

void PresetBrowserSidebar::paintRow(Graphics& graphics, const Row& row,
        Rectangle<int> bounds, bool hovered) {
    using namespace CanvasChromePalette;
    if (row.kind == Kind::Heading) {
        graphics.setColour(mutedText);
        graphics.setFont(FontOptions(11.f, Font::bold));
        graphics.drawText(row.name, bounds.reduced(6, 0), Justification::centredLeft);
        return;
    }
    const bool tag = row.kind == Kind::Tag;
    const bool active = tag ? filters.contains(row.name) : row.kind == Kind::Pack && selectedPack == row.name;
    const Colour accent = tag ? groups[groupFor(row.name)].colour : focus;
    if (active || hovered) {
        graphics.setColour(active ? accent.withAlpha(0.19f) : hoveredControlSurface);
        graphics.fillRoundedRectangle(bounds.toFloat().reduced(0.f, 1.f), 4.f);
    }
    bounds.removeFromLeft(row.indent);
    auto marker = bounds.removeFromLeft(20).toFloat();
    graphics.setColour(accent);
    if (tag) {
        paintTag(graphics, row, marker, bounds.removeFromRight(editWidth).toFloat(), hovered, accent);
    } else if (row.branch || row.kind == Kind::More) {
        const bool expanded = row.branch ? !collapsed.contains(row.name) : showMore;
        Path arrow;
        arrow.addTriangle(0.f, 0.f, 6.f, 4.f, 0.f, 8.f);
        if (expanded) {
            arrow.applyTransform(AffineTransform::rotation(MathConstants<float>::halfPi));
        }
        arrow.scaleToFit(marker.getX() + 6.f, marker.getCentreY() - 4.f, 8.f, 8.f, true);
        graphics.fillPath(arrow);
    }

    if (row.kind != Kind::More) {
        graphics.setColour(active ? accent : mutedText);
        graphics.setFont(FontOptions(11.f));
        graphics.drawText(String(row.count), bounds.removeFromRight(32).reduced(4, 0), Justification::centredRight);
    }
    graphics.setColour(active ? accent : text);
    graphics.setFont(FontOptions(13.f, active ? Font::bold : Font::plain));
    const auto label = row.kind != Kind::Pack ? row.name
            : row.name.isEmpty() ? "All presets" : row.name.fromLastOccurrenceOf("/", false, false);
    graphics.drawText(label, bounds, Justification::centredLeft);
}

void PresetBrowserSidebar::paintTag(Graphics& graphics, const Row& row, Rectangle<float> marker,
        Rectangle<float> edit, bool hovered, Colour accent) const {
    graphics.fillEllipse(marker.withSizeKeepingCentre(7.f, 7.f));
    const bool member = assigned.contains(row.name, true);
    if (editable) {
        if (edit.contains(hover.toFloat())) {
            graphics.setColour(accent.withAlpha(0.25f));
            graphics.fillRoundedRectangle(edit.reduced(2.f), 4.f);
        }
        graphics.setColour(member ? accent : hovered
                ? CanvasChromePalette::text : CanvasChromePalette::mutedText.withAlpha(0.52f));
        graphics.fillRect(edit.withSizeKeepingCentre(10.f, 1.5f));
        if (!member) {
            graphics.fillRect(edit.withSizeKeepingCentre(1.5f, 10.f));
        }
    }
}

void PresetBrowserSidebar::mouseMove(const MouseEvent& event) {
    hover = event.getPosition();
    const int index = hover.y / rowHeight;
    const bool clickable = isPositiveAndBelow(index, (int) rows.size())
            && rows[(size_t) index].kind != Kind::Heading;
    setMouseCursor(clickable ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
    repaint();
}

void PresetBrowserSidebar::mouseExit(const MouseEvent&) {
    hover = { -1, -1 };
    repaint();
}

void PresetBrowserSidebar::mouseUp(const MouseEvent& event) {
    const int index = event.y / rowHeight;
    if (!event.mouseWasClicked() || event.mods.isPopupMenu()
            || !getLocalBounds().reduced(inset, 0).contains(event.getPosition())
            || index >= (int) rows.size()) {
        return;
    }
    const auto row = rows[(size_t) index];
    if (row.kind == Kind::Heading) {
        return;
    }
    if (row.kind == Kind::More) {
        showMore = !showMore;
        rebuildRows();
        return;
    }
    if (row.branch && event.x < inset + 20 + row.indent) {
        toggle(collapsed, row.name);
        rebuildRows();
        return;
    }
    if (row.kind == Kind::Pack) {
        selectedPack = row.name;
    } else if (event.x >= getWidth() - inset - editWidth) {
        if (editable && onEdit) {
            onEdit(row.name);
        }
        return;
    } else {
        toggle(filters, row.name);
    }
    rebuildRows();
    if (onFilter) {
        onFilter();
    }
}

}
