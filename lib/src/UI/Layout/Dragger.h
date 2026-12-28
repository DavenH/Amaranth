#pragma once

#include <functional>

#include "JuceHeader.h" // IWYU pragma: keep

#include "DraggerGesture.h"
#include "../../App/SingletonAccessor.h"
#include "../../Obj/Ref.h"
#include "../Presentation/DraggerPresentation.h"
#include "Obj/Deletable.h"

class PanelPair;
class SingletonRepo;

class Dragger :
        public Component
    ,   public Deletable
    ,   public SingletonAccessor {
public:
    class Listener {
    public:
        virtual ~Listener() = default;

        virtual void dragStarted() = 0;
        virtual void dragEnded() = 0;
    };

    /* ----------------------------------------------------------------------------- */

    explicit Dragger(SingletonRepo* repo);

    void mouseDrag(const MouseEvent& e) override;
    void mouseEnter(const MouseEvent& e) override;
    void mouseUp(const MouseEvent& e) override;
    void paint(Graphics& g) override;
    void resized() override;
    void setPanelPair(PanelPair* pair);
    void setPortionInput(std::function<void(float)> input);

    void addListener(Listener* listener)    { listeners.add(listener); }
    PanelPair* getPair()                   { return pair; }

    void mouseDown(const MouseEvent& e) override;
    virtual void update(int diff);

private:
    DraggerPresentation::Orientation orientation { DraggerPresentation::Orientation::Stacked };
    DraggerGesture gesture;
    DraggerPresentation::Frame presentation;

    Ref<PanelPair> pair;
    ListenerList<Listener> listeners;
    std::function<void(float)> portionInput;
};
