#include <cmath>

#include <App/Doc/PresetJson.h>

#include "CycleLayoutDocument.h"

CycleLayoutDocument::CycleLayoutDocument(SingletonRepo* repo, Document& document) :
        SingletonAccessor (repo, "CycleLayoutDocument")
    ,   document          (&document) {
    document.bindSection(*this, *this, "mainPanel", "MainPanel");
    document.addListener(this);
}

CycleLayoutDocument::~CycleLayoutDocument() {
    masterReference.clear();
    detach();
}

void CycleLayoutDocument::detach() {
    if (document != nullptr) {
        document->removeListener(this);
        document->unbindSection(*this);
        document = nullptr;
        loading = false;
    }
}

CycleLayoutDocument::Subscription::Subscription(CycleLayoutDocument& owner, Listener& listener) :
        owner    (&owner)
    ,   listener (&listener) {
}

CycleLayoutDocument::Subscription::~Subscription() {
    if (auto* source = owner.get()) {
        source->listeners.remove(listener);
    }
}

std::unique_ptr<CycleLayoutDocument::Subscription> CycleLayoutDocument::subscribe(Listener& listener) {
    jassert(!listeners.contains(&listener));
    auto subscription = std::unique_ptr<Subscription>(new Subscription(*this, listener));
    listeners.add(&listener);
    return subscription;
}

bool CycleLayoutDocument::setPortion(CycleLayout::Dragger dragger, float portion) {
    if (static_cast<std::size_t>(dragger) >= CycleLayout::draggerCount || !std::isfinite(portion)) {
        return false;
    }
    auto& value = current.*CycleLayout::draggerBinding(dragger).ratio;
    if (value == portion) {
        return false;
    }
    value = portion;
    publish(dragger, false);
    return true;
}

void CycleLayoutDocument::restore(const CycleLayout::Ratios& ratios) {
    current = ratios;
    publish(CycleLayout::Dragger::Count, true);
}

void CycleLayoutDocument::publish(CycleLayout::Dragger dragger, bool fromRestore) {
    if (loading) {
        return;
    }
    const Change change { current, dragger, fromRestore, ++generation };
    listeners.call(&Listener::layoutRatiosChanged, change);
}

void CycleLayoutDocument::documentAboutToLoad() {
    loading = true;
}

void CycleLayoutDocument::documentHasLoaded() {
    loading = false;
    publish(CycleLayout::Dragger::Count, true);
}

void CycleLayoutDocument::writeXML(juce::XmlElement* element) const {
    auto* layout = element->createNewChildElement("MainPanel");
    layout->setAttribute("CV_WholeDragger", current.cv_wholePortion);
    layout->setAttribute("CV_MiddleDragger", current.cv_middlePortion);
    layout->setAttribute("CV_EnvSpectDragger", current.cv_surfEnvPortion);
    layout->setAttribute("CV_SpectSurfDragger", current.cv_spectSurfPortion);
    layout->setAttribute("XV_WholeDragger", current.xv_wholePortion);
    layout->setAttribute("XV_TopBttmDragger", current.xv_topBttmPortion);
    layout->setAttribute("XV_SpectSurfDragger", current.xv_spectSurfPortion);
    layout->setAttribute("XV_EnvDfmImpDragger", current.xv_envDfmImpPortion);
    layout->setAttribute("XV_DfrmImpDragger", current.xv_dfrmImpPortion);
}

bool CycleLayoutDocument::readXML(const juce::XmlElement* element) {
    const auto* layout = element != nullptr ? element->getChildByName("MainPanel") : nullptr;
    if (layout == nullptr) {
        return false;
    }
    auto ratios = current;
    ratios.cv_wholePortion = layout->getDoubleAttribute("CV_WholeDragger", ratios.cv_wholePortion);
    ratios.cv_middlePortion = layout->getDoubleAttribute("CV_MiddleDragger", ratios.cv_middlePortion);
    ratios.cv_spectSurfPortion = layout->getDoubleAttribute("CV_SpectSurfDragger", ratios.cv_spectSurfPortion);
    // Retain MainPanel's direct-XML read key. Its writer and legacy migration
    // use CV_EnvSpectDragger; correcting that mismatch is a separate decision.
    ratios.cv_surfEnvPortion = layout->getDoubleAttribute("CV_SurfEnvDragger", ratios.cv_surfEnvPortion);
    ratios.xv_wholePortion = layout->getDoubleAttribute("XV_WholeDragger", ratios.xv_wholePortion);
    ratios.xv_topBttmPortion = layout->getDoubleAttribute("XV_TopBttmDragger", ratios.xv_topBttmPortion);
    ratios.xv_spectSurfPortion = layout->getDoubleAttribute("XV_SpectSurfDragger", ratios.xv_spectSurfPortion);
    ratios.xv_dfrmImpPortion = layout->getDoubleAttribute("XV_DfrmImpDragger", ratios.xv_dfrmImpPortion);
    ratios.xv_envDfmImpPortion = layout->getDoubleAttribute("XV_EnvDfmImpDragger", ratios.xv_envDfmImpPortion);
    restore(ratios);
    return true;
}

juce::var CycleLayoutDocument::writeJSON() const {
    auto layout = PresetJson::object();
    auto collapsed = PresetJson::object();
    auto unified = PresetJson::object();
    collapsed->setProperty("wholeDragger", current.cv_wholePortion);
    collapsed->setProperty("middleDragger", current.cv_middlePortion);
    collapsed->setProperty("envSpectDragger", current.cv_surfEnvPortion);
    collapsed->setProperty("spectSurfDragger", current.cv_spectSurfPortion);
    unified->setProperty("wholeDragger", current.xv_wholePortion);
    unified->setProperty("topBottomDragger", current.xv_topBttmPortion);
    unified->setProperty("spectSurfDragger", current.xv_spectSurfPortion);
    unified->setProperty("envDeformerImpulseDragger", current.xv_envDfmImpPortion);
    unified->setProperty("deformerImpulseDragger", current.xv_dfrmImpPortion);
    layout->setProperty("collapsedView", PresetJson::toVar(collapsed));
    layout->setProperty("unifiedView", PresetJson::toVar(unified));
    return PresetJson::toVar(layout);
}

bool CycleLayoutDocument::readJSON(const juce::var& object) {
    const auto collapsed = PresetJson::property(object, "collapsedView");
    const auto unified = PresetJson::property(object, "unifiedView");
    if (PresetJson::getObject(collapsed) == nullptr || PresetJson::getObject(unified) == nullptr) {
        return false;
    }
    auto ratios = current;
    ratios.cv_wholePortion = PresetJson::doubleProperty(collapsed, "wholeDragger", ratios.cv_wholePortion);
    ratios.cv_middlePortion = PresetJson::doubleProperty(collapsed, "middleDragger", ratios.cv_middlePortion);
    ratios.cv_surfEnvPortion = PresetJson::doubleProperty(collapsed, "envSpectDragger", ratios.cv_surfEnvPortion);
    ratios.cv_spectSurfPortion = PresetJson::doubleProperty(collapsed, "spectSurfDragger", ratios.cv_spectSurfPortion);
    ratios.xv_wholePortion = PresetJson::doubleProperty(unified, "wholeDragger", ratios.xv_wholePortion);
    ratios.xv_topBttmPortion = PresetJson::doubleProperty(unified, "topBottomDragger", ratios.xv_topBttmPortion);
    ratios.xv_spectSurfPortion = PresetJson::doubleProperty(unified, "spectSurfDragger", ratios.xv_spectSurfPortion);
    ratios.xv_envDfmImpPortion = PresetJson::doubleProperty(unified, "envDeformerImpulseDragger", ratios.xv_envDfmImpPortion);
    ratios.xv_dfrmImpPortion = PresetJson::doubleProperty(unified, "deformerImpulseDragger", ratios.xv_dfrmImpPortion);
    restore(ratios);
    return true;
}
