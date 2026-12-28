#pragma once

#include "../MiscGraphics.h"
#include "../Presentation/SelectionCursorPresentation.h"
#include "../../Inter/Interactor.h"
#include "../../App/Settings.h"
#include "../../App/SingletonRepo.h"

class CursorHelper {
public:
    static MouseCursor getCursor(SingletonRepo* repo, Interactor* i) {
        if (i == nullptr) {
            return MouseCursor::NormalCursor;
        }

        PanelState& state = i->state;
        bool is3D         = i->is3DInteractor();
        int tool          = getSetting(Tool);
        int highlitCorner = getStateValue(HighlitCorner);

        const ModifierKeys& mods = ModifierKeys::getCurrentModifiers();

        if (const auto cursor = SelectionCursorPresentation::handle(highlitCorner)) {
            return selectionCursor(repo, *cursor);
        } else if (tool == Tools::Nudge) {
            return i->isCursorApplicable(tool)
                       ? getObj(MiscGraphics).getCursor(MiscGraphics::NotApplicableCursor)
                       : is3D
                             ? MouseCursor::UpDownResizeCursor
                             : MouseCursor::LeftRightResizeCursor;
        } else if (const auto cursor = SelectionCursorPresentation::authoringTool(is3D,
                tool == Tools::Pencil, tool == Tools::Axe, mods.isRightButtonDown())) {
            return selectionCursor(repo, *cursor);
        }
        return selectionCursor(repo, SelectionCursorPresentation::selector(
                { -1, i->state.actionState == PanelState::BoxSelecting,
                  mods.isShiftDown(), mods.isCommandDown(), i->mouseFlag(WithinReshapeThresh) }));
    }

    static void setCursor(SingletonRepo* repo, Component* c, Interactor* i) {
        if (c != nullptr) {
            c->setMouseCursor(getCursor(repo, i));
        }
    }

private:
    static MouseCursor selectionCursor(SingletonRepo* repo, SelectionCursorPresentation::Kind kind) {
        using Kind = SelectionCursorPresentation::Kind;
        switch (kind) {
            case Kind::HResize:      return MouseCursor::LeftRightResizeCursor;
            case Kind::VResize:      return MouseCursor::UpDownResizeCursor;
            case Kind::Move:         return MouseCursor::UpDownLeftRightResizeCursor;
            case Kind::DraggingHand: return MouseCursor::DraggingHandCursor;
            case Kind::BoxAdd:       return getObj(MiscGraphics).getCursor(MiscGraphics::CrossAddCursor);
            case Kind::BoxSubtract:  return getObj(MiscGraphics).getCursor(MiscGraphics::CrossSubCursor);
            case Kind::Cross:        return getObj(MiscGraphics).getCursor(MiscGraphics::CrossCursor);
            case Kind::Pencil:       return getObj(MiscGraphics).getCursor(MiscGraphics::PencilCursor);
            case Kind::PencilEdit:   return getObj(MiscGraphics).getCursor(MiscGraphics::PencilEditCursor);
            case Kind::Hidden:       return MouseCursor::NoCursor;
            case Kind::NotApplicable: return getObj(MiscGraphics).getCursor(MiscGraphics::NotApplicableCursor);
        }
        return MouseCursor::NormalCursor;
    }
};
