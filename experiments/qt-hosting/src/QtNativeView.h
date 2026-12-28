#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include <QObject>

#include <memory>

class QQuickView;
class QWindow;

class QtNativeView final : public QObject,
                           public juce::Component,
                           private juce::ComponentMovementWatcher {
public:
    QtNativeView();
    ~QtNativeView() override;

private:
    bool eventFilter(QObject*, QEvent*) override;
    void componentMovedOrResized(bool, bool) override;
    void componentPeerChanged() override;
    void componentVisibilityChanged() override;

    std::unique_ptr<QWindow> foreignParent;
    std::unique_ptr<QQuickView> view;
    std::unique_ptr<juce::XEmbedComponent> embedding;
};
