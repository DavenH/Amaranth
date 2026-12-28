#include <App/EditWatcher.h>
#include <App/SingletonRepo.h>
#include <Audio/ModulationService.h>
#include <Definitions.h>
#include <UI/IConsole.h>
#include <UI/MiscGraphics.h>

#include "ModMatrixPanel.h"
#include "Morphing/MorphPanel.h"
#include "../CycleGraphicsUtils.h"
#include "../../App/KeyboardInputHandler.h"
#include "../../App/CycleTour.h"

namespace {

PopupMenu popupMenu(const std::vector<ModMatrixPresentation::MenuEntry>& entries) {
    PopupMenu menu;
    for (const auto& entry : entries) {
        if (entry.id == 0) {
            menu.addSubMenu(entry.text, popupMenu(entry.children));
        } else {
            menu.addItem(entry.id, entry.text);
        }
    }
    return menu;
}

Array<ModMatrixPanel::HeaderElement> legacyHeaders(const std::vector<ModMatrixPresentation::Header>& headers) {
    Array<ModMatrixPanel::HeaderElement> result;
    for (const auto& header : headers) {
        ModMatrixPanel::HeaderElement element(header.name, header.id);
        element.shortName = header.shortName;
        result.add(element);
    }
    return result;
}

}

ModMatrix::ModMatrix(SingletonRepo* repo, ModMatrixPanel* panel) :
        SingletonAccessor(repo, "ModMatrix")
    ,   panel(panel)
    ,   tableListBox(new TableListBox({}, this)) {
    addAndMakeVisible(tableListBox.get());
}

int ModMatrix::getNumRows() {
    return panel->inputs.size();
}

void ModMatrix::resized() {
    tableListBox->setBounds(getLocalBounds());
}

void ModMatrix::paintRowBackground(Graphics& g, int rowNumber, int width, int height, bool rowIsSelected) {
}

void ModMatrix::paintCell(Graphics& g, int rowNumber, int columnId, int width, int height, bool rowIsSelected) {
}

Component* ModMatrix::refreshComponentForCell(int row, int columnId, bool isRowSelected, Component* component) {
    const int column = columnIdToIndex(columnId);
    if (column < 0) {
        return nullptr;
    }
    delete component;
    return new ColourCheckbox(this, row, column);
}

void ModMatrix::cycleDimensionMapping(int row, int col) {
    panel->cycleDimensionMapping(row, col);
}

void ModMatrix::ColourCheckbox::mouseDown(const MouseEvent& e) {
    Component::SafePointer<ColourCheckbox> safeThis(this);
    if (e.mods.isLeftButtonDown()) {
        modMatrix->cycleDimensionMapping(row, col);
    } else if (e.mods.isRightButtonDown()) {
        modMatrix->showDimensionsPopup(this, e.getScreenPosition());
    }
    if (safeThis != nullptr) {
        safeThis->repaint();
    }
}

void ModMatrix::showDimensionsPopup(ColourCheckbox* checkbox, juce::Point<int> screenPosition) {
    int inputId;
    int outputId;
    panel->getIds(checkbox->row, checkbox->col, inputId, outputId);
    if (inputId < 0 || outputId < 0) {
        return;
    }
    panel->refreshStructure();
    auto& service = getObj(ModulationService);
    const int oldDim = service.dimensionFor(inputId, outputId);
    const bool active = service.canEditCell(inputId, outputId);

    PopupMenu menu;
    menu.addItem(1, "None", active, oldDim == ModMatrixPanel::NullDim);
    menu.addItem(3, "Red", active, oldDim == ModMatrixPanel::RedDim);
    menu.addItem(4, "Blue", active, oldDim == ModMatrixPanel::BlueDim);
    const auto options = PopupMenu::Options()
        .withStandardItemHeight(24)
        .withTargetComponent(panel.get())
        .withTargetScreenArea(Rectangle<int>(screenPosition.x, screenPosition.y, 1, 1));
    Component::SafePointer<ModMatrixPanel> safePanel(panel.get());
    menu.showMenuAsync(options, [safePanel, inputId, outputId](int result) {
        if (safePanel != nullptr && result != 0) {
            auto& service = safePanel->getSingletonRepo()->get<ModulationService>("ModulationService");
            safePanel->commandFinished(service.setInteractiveMapping(inputId, outputId, result - 2));
        }
    });
}

int ModMatrix::columnIdToIndex(int columnId) {
    return getListbox().getHeader().getIndexOfColumnId(columnId, true);
}

void ModMatrix::ColourCheckbox::paint(Graphics& g) {
    ModMatrixPanel* panel = modMatrix->panel;
    int inputId;
    int outputId;
    panel->getIds(row, col, inputId, outputId);
    auto& service = panel->getSingletonRepo()->get<ModulationService>("ModulationService");
    const int dimension = service.dimensionFor(inputId, outputId);
    const bool pressed = isMouseButtonDown();
    const auto cell = ModMatrixPresentation::cellStyle(getWidth(), getHeight(), row, col,
        panel->inputs.size(), panel->outputs.size(), dimension, pressed,
        pressed && service.canEditCell(inputId, outputId));

    g.fillAll(cell.background);
    g.setColour(cell.border);
    for (const auto& border : cell.borders) {
        g.fillRect(border);
    }
    if (cell.active) {
        g.setGradientFill(ColourGradient(cell.gradientStart, cell.gradientCentre,
                                        cell.gradientEnd, cell.gradientEdge, cell.radial));
        g.fillRect(cell.tile);
        if (cell.locked) {
            g.drawImageAt(panel->lockImage, cell.lockPosition.x, cell.lockPosition.y);
        }
    }
}

ModMatrixPanel::ModMatrixPanel(SingletonRepo* repo) :
        ParameterGroup::Worker(repo, "ModMatrixPanel")
    ,   SingletonAccessor(repo, "ModMatrixPanel")
    ,   modMatrix(repo, this)
    ,   addInputBtn("Add Source")
    ,   addDestBtn("Add Dest")
    ,   closeButton("Close") {
    addAndMakeVisible(&modMatrix);
    auto& listbox = modMatrix.getListbox();
    listbox.setRowHeight(gridSize);
    listbox.getHeader().setVisible(false);
    listbox.setHeaderHeight(0);
    listbox.getViewport()->getVerticalScrollBar().addListener(this);
    listbox.getViewport()->getHorizontalScrollBar().addListener(this);
    addDestBtn.getProperties().set("inactive", "");
    addInputBtn.getProperties().set("inactive", "");

    addAndMakeVisible(&addDestBtn);
    addAndMakeVisible(&addInputBtn);
    addAndMakeVisible(&utilityArea);
    addAndMakeVisible(&sourceArea);
    addAndMakeVisible(&destArea);
    addAndMakeVisible(&closeButton);
    addDestBtn.addListener(this);
    addInputBtn.addListener(this);
    closeButton.addListener(this);
    for (int i = 0; i < utilityCount; ++i) {
        auto* knob = new HSlider(repo, "#" + String(i + 1), "Utility parameter " + String(i + 1), true);
        paramGroup->addSlider(knob);
        addAndMakeVisible(knob);
    }
    paramGroup->listenToKnobs();
}

ModMatrixPanel::~ModMatrixPanel() {
    stopTimer();
}

void ModMatrixPanel::init() {
    lockImage = getObj(MiscGraphics).getIcon(8, 8);
    refreshPresentation();
    startTimerHz(30);
}

void ModMatrixPanel::timerCallback() {
    refreshPresentation();
}

void ModMatrixPanel::refreshPresentation() {
    refreshStructure();
    refreshUtilities();
    refreshDiagnostics();
}

void ModMatrixPanel::refreshStructure() {
    auto& service = getObj(ModulationService);
    if (presentationRevision == service.structureRevision()) {
        return;
    }
    const auto snapshot = service.snapshot();
    presentation = ModMatrixPresentation::structure(snapshot.inputs, snapshot.outputs, snapshot.mappings, snapshot.layout);
    inputs = legacyHeaders(presentation.inputs);
    outputs = legacyHeaders(presentation.outputs);
    mappings.clearQuick();
    for (const auto& mapping : snapshot.mappings) {
        mappings.add(mapping);
    }

    // Header and table updates can synchronously query this presentation again.
    presentationRevision = snapshot.revision;
    auto& header = modMatrix.getListbox().getHeader();
    header.removeAllColumns();
    const int flags = TableHeaderComponent::visible | TableHeaderComponent::notResizableOrSortable;
    for (const auto& output : outputs) {
        header.addColumn(output.name, output.id, gridSize, gridSize, gridSize, flags);
    }
    modMatrix.getListbox().updateContent();
    getObj(MorphPanel).setRedBlueStrings(presentation.redLabel, presentation.blueLabel);
    repaint();
}

void ModMatrixPanel::refreshUtilities() {
    const auto values = getObj(ModulationService).utilityValues();
    for (int index = 0; index < utilityCount; ++index) {
        paramGroup->setKnobDisplayValue(index,
                CycleDsp::ModulationModel::unitUtilityValue(values[static_cast<size_t>(index)]));
    }
}

void ModMatrixPanel::refreshDiagnostics() {
    const auto diagnostics = getObj(ModulationService).loadDiagnostics();
    const bool changed = diagnostics.invalidOutputs != displayedDiagnostics.invalidOutputs
                         || diagnostics.invalidMappings != displayedDiagnostics.invalidMappings;
    displayedDiagnostics = diagnostics;
    if (changed && (diagnostics.invalidOutputs != 0 || diagnostics.invalidMappings != 0)) {
        showImportant("Warning: skipped " + String(diagnostics.invalidOutputs) + " invalid mod outputs and "
                      + String(diagnostics.invalidMappings) + " invalid mod mappings");
    }
}

const Array<ModMatrixPanel::Mapping>& ModMatrixPanel::getMappings() {
    refreshStructure();
    return mappings;
}

const Array<ModMatrixPanel::HeaderElement>& ModMatrixPanel::getInputs() {
    refreshStructure();
    return inputs;
}

const Array<ModMatrixPanel::HeaderElement>& ModMatrixPanel::getOutputs() {
    refreshStructure();
    return outputs;
}

void ModMatrixPanel::commandFinished(bool changed, bool update) {
    if (changed) {
        getObj(EditWatcher).setHaveEditedWithoutUndo(true);
    }
    if (update) {
        refreshStructure();
        repaint();
    }
}

void ModMatrixPanel::scrollBarMoved(ScrollBar* bar, double newRange) {
    repaint();
}

void ModMatrixPanel::paint(Graphics& g) {
    getObj(CycleGraphicsUtils).fillBlackground(this, g);
    const auto& port = *modMatrix.getListbox().getViewport();
    const auto labels = ModMatrixPresentation::labels(ModMatrixPresentation::frame(getWidth(), getHeight()),
                                                     port.getViewPosition());
    g.setColour(labels.titleInk);
    g.setFont(labels.titleFontHeight);
    g.drawFittedText("Destination", labels.destinationTitle, Justification::centred, 1);
    getObj(MiscGraphics).drawTransformedText(g, "Source",
        AffineTransform::rotation(labels.titleRotation).translated(labels.sourceTitle.toFloat()));
    getObj(MiscGraphics).drawTransformedText(g, "Utility Params",
        AffineTransform::rotation(labels.titleRotation).translated(labels.utilityTitle.toFloat()));
    g.setFont(labels.headerFontHeight);
    g.setColour(labels.headerInk);
    {
        Graphics::ScopedSaveState savedState(g);
        g.reduceClipRegion(labels.sourceClip);
        auto bounds = labels.firstSource;
        for (const auto& input : inputs) {
            g.drawText(input.name, bounds, Justification::right, true);
            bounds.translate(0, gridSize);
        }
    }
    auto transform = AffineTransform::rotation(labels.destinationRotation).translated(labels.firstDestination.toFloat());
    g.reduceClipRegion(labels.destinationClip);
    for (const auto& output : outputs) {
        getObj(MiscGraphics).drawTransformedText(g, output.name, transform);
        transform = transform.translated(gridSize, 0);
    }
    if (pendingFocusGrab) {
        grabKeyboardFocus();
        pendingFocusGrab = false;
    }
}

void ModMatrixPanel::comboBoxChanged(ComboBox* combobox) {
}

void ModMatrixPanel::buttonClicked(Button* button) {
    if (button == &closeButton) {
        removeFromDesktop();
        setVisible(false);
        return;
    }
    const bool input = button == &addInputBtn;
    PopupMenu menu = input ? getInputMenu() : getOutputMenu(MeshTypes);
    const auto options = PopupMenu::Options()
        .withTargetScreenArea(button->getScreenBounds())
        .withItemThatMustBeVisible(1)
        .withStandardItemHeight(24);
    Component::SafePointer<ModMatrixPanel> safePanel(this);
    menu.showMenuAsync(options, [safePanel, input](int id) {
        if (safePanel != nullptr && id != 0) {
            if (input) {
                safePanel->addInput(id);
            } else {
                safePanel->addDestination(id);
            }
            safePanel->selfSize();
        }
    });
}

void ModMatrixPanel::resized() {
    const auto frame = ModMatrixPresentation::frame(getWidth(), getHeight());
    modMatrix.setBounds(frame.matrix);
    addInputBtn.setBounds(frame.addInput);
    addDestBtn.setBounds(frame.addDestination);
    for (int i = 0; i < paramGroup->getNumParams(); ++i) {
        paramGroup->getKnob<Slider>(i)->setBounds(frame.utilities[static_cast<std::size_t>(i)]);
    }
    utilityArea.toBack();
    utilityArea.setBounds(frame.utilityArea);
    sourceArea.toBack();
    sourceArea.setBounds(frame.sourceArea);
    destArea.toBack();
    destArea.setBounds(frame.destArea);
    closeButton.setBounds(frame.close);
}

void ModMatrixPanel::addDestination(int id, bool update) {
    commandFinished(getObj(ModulationService).addDestination(id), update);
}

void ModMatrixPanel::addInput(int id, bool update) {
    commandFinished(getObj(ModulationService).addInput(id), update);
}

int ModMatrixPanel::getOutputStride(int groupId) {
    return getObj(ModulationService).layout().stride(groupId);
}

String ModMatrixPanel::getInputName(int id) {
    return ModMatrixPresentation::inputName(id);
}

String ModMatrixPanel::getInputShortName(int id) {
    return ModMatrixPresentation::inputShortName(id);
}

String ModMatrixPanel::getOutputName(int id) {
    return ModMatrixPresentation::outputName(getObj(ModulationService).targetFor(id));
}

void ModMatrixPanel::addToMenu(int id, PopupMenu& menu) {
    menu.addItem(id, getInputName(id));
}

PopupMenu ModMatrixPanel::getInputMenu() {
    refreshStructure();
    return popupMenu(ModMatrixPresentation::inputMenu(presentation));
}

bool ModMatrixPanel::isNotInInputs(int id) {
    refreshStructure();
    return !presentation.hasInput(id);
}

bool ModMatrixPanel::isNotInOutputs(int id) {
    refreshStructure();
    return !presentation.hasOutput(id);
}

PopupMenu ModMatrixPanel::getOutputMenu(int source) {
    refreshStructure();
    return popupMenu(ModMatrixPresentation::outputMenu(getObj(ModulationService).layout(), presentation,
                                                      static_cast<ModMatrixPresentation::MenuKind>(source)));
}

int ModMatrixPanel::getMappingOrder(int outputId) {
    return getOutputStride(toLayerIndex(outputId).groupId);
}

Component* ModMatrixPanel::getComponent(int which) {
    switch (which) {
        case CycleTour::TargMatrixSource: return &sourceArea;
        case CycleTour::TargMatrixAddDest: return &addDestBtn;
        case CycleTour::TargMatrixAddSource: return &addInputBtn;
        case CycleTour::TargMatrixDest: return &destArea;
        case CycleTour::TargMatrixGrid: return &modMatrix;
        case CycleTour::TargMatrixUtility: return &utilityArea;
        default: return nullptr;
    }
}

bool ModMatrixPanel::keyPressed(const KeyPress& press) {
    return getObj(KeyboardInputHandler).keyPressed(press, this);
}

void ModMatrixPanel::writeXML(XmlElement* element) const {
    getObj(ModulationService).writeXML(element);
}

bool ModMatrixPanel::readXML(const XmlElement* element) {
    const bool result = getObj(ModulationService).readXML(element);
    refreshPresentation();
    return result;
}

var ModMatrixPanel::writeJSON() const {
    return getObj(ModulationService).writeJSON();
}

bool ModMatrixPanel::readJSON(const var& object) {
    const bool result = getObj(ModulationService).readJSON(object);
    refreshPresentation();
    return result;
}

int ModMatrixPanel::indexOfMapping(int inputId, int outputId) {
    return getObj(ModulationService).indexOfMapping(inputId, outputId);
}

void ModMatrixPanel::getIds(int row, int col, int& inputId, int& outputId) {
    inputId = isPositiveAndBelow(row, inputs.size()) ? inputs.getReference(row).id : -1;
    outputId = isPositiveAndBelow(col, outputs.size()) ? outputs.getReference(col).id : -1;
}

void ModMatrixPanel::cycleDimensionMapping(int row, int col) {
    int inputId;
    int outputId;
    getIds(row, col, inputId, outputId);
    if (inputId >= 0 && outputId >= 0) {
        commandFinished(getObj(ModulationService).cycleMapping(inputId, outputId));
    }
}

void ModMatrixPanel::mappingChanged(int mappingIndex, int inputId, int outputId, int oldDim, int newDim) {
    // Legacy indices are not handles: the service resolves the current pair under its command lock.
    commandFinished(getObj(ModulationService).setMapping(inputId, outputId, newDim));
}

void ModMatrixPanel::route(float value, int inputId, int voiceIndex) {
    getObj(ModulationService).route(value, inputId, voiceIndex);
}

void ModMatrixPanel::initializeDefaults() {
    commandFinished(getObj(ModulationService).initializeDefaults());
}

void ModMatrixPanel::selfSize() {
    refreshStructure();
    const auto size = ModMatrixPresentation::preferredSize(inputs.size(), outputs.size());
    setSize(size.x, size.y);
}

String ModMatrixPanel::getDimString(int dim) {
    refreshStructure();
    return ModMatrixPresentation::dimensionLabel(presentation, mappings.begin(),
                                                 static_cast<std::size_t>(mappings.size()), dim);
}

float ModMatrixPanel::getUtilityValue(int utilityIndex) {
    return static_cast<float>(getObj(ModulationService).utilityValue(utilityIndex));
}

void ModMatrixPanel::setUtilityValue(int utilityIndex, float value) {
    getObj(ModulationService).setUtilityValue(utilityIndex, value);
    refreshUtilities();
}

bool ModMatrixPanel::shouldTriggerGlobalUpdate(Slider* slider) {
    return false;
}

bool ModMatrixPanel::shouldTriggerLocalUpdate(Slider* slider) {
    return false;
}

bool ModMatrixPanel::updateDsp(int knobIndex, double knobValue, bool doFurtherUpdate) {
    getObj(ModulationService).setUtilityValue(knobIndex, knobValue);
    return true;
}

void ModMatrixPanel::setMatrixCell(int inputId, int outputId, int dim) {
    commandFinished(getObj(ModulationService).setMapping(inputId, outputId, dim));
}

void ModMatrixPanel::setPendingFocusGrab(bool val) {
  #if JUCE_MAC
    postMessage(new Message());
  #endif
    pendingFocusGrab = val;
}

void ModMatrixPanel::handleMessage(const Message& message) {
  #if JUCE_MAC
    if (!hasKeyboardFocus(false)) {
        postMessage(new Message());
    }
    grabKeyboardFocus();
  #endif
}

MeshLibrary::GroupLayerPair ModMatrixPanel::toLayerIndex(int outputId) {
    return getObj(ModulationService).toLayerIndex(outputId);
}
