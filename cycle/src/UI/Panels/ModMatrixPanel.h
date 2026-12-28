#pragma once

#include <cstdint>
#include <limits>

#include <App/MeshLibrary.h>
#include <App/SingletonAccessor.h>
#include <Audio/CycleDsp/ModulationModel.h>
#include <Obj/Ref.h>
#include <UI/ParameterGroup.h>

#include "JuceHeader.h"
#include "../TourGuide.h"
#include "../Presentation/ModMatrixPresentation.h"

class ModMatrixPanel;

class ModMatrix :
        public Component
    ,   public TableListBoxModel
    ,   public SingletonAccessor {
public:
    ModMatrix(SingletonRepo* repo, ModMatrixPanel* panel);
    ~ModMatrix() override = default;

    void resized() override;
    int getNumRows() override;
    void cellClicked(int rowNumber, int columnId, const MouseEvent& e) override {}
    Component* refreshComponentForCell(int rowNumber, int columnId, bool isRowSelected,
                                      Component* existingComponentToUpdate) override;
    void paintRowBackground(Graphics& g, int rowNumber, int width, int height, bool rowIsSelected) override;
    void paintCell(Graphics& g, int rowNumber, int columnId, int width, int height, bool rowIsSelected) override;
    void cycleDimensionMapping(int row, int col);
    int columnIdToIndex(int col);

    TableListBox& getListbox() { return *tableListBox; }

    class ColourCheckbox : public Component {
    public:
        ColourCheckbox(ModMatrix* matrix, int row, int col) :
                modMatrix(matrix)
            ,   row(row)
            ,   col(col) {
            setMouseCursor(MouseCursor::PointingHandCursor);
        }

        void paint(Graphics& g) override;
        void mouseDown(const MouseEvent& e) override;
        void mouseUp(const MouseEvent& e) override { repaint(); }

        Ref<ModMatrix> modMatrix;
        int row;
        int col;
    };

    void showDimensionsPopup(ColourCheckbox* checkbox, juce::Point<int> screenPosition);
    Ref<ModMatrixPanel> panel;

private:
    std::unique_ptr<TableListBox> tableListBox;

    JUCE_LEAK_DETECTOR(ModMatrix)
};

class ModMatrixPanel :
        public juce::Component
    ,   public Button::Listener
    ,   public ComboBox::Listener
    ,   public ScrollBar::Listener
    ,   public ParameterGroup::Worker
    ,   public MessageListener
    ,   public SingletonAccessor
    ,   public TourGuide
    ,   public CycleDsp::ModulationIds
    ,   private juce::Timer {
public:
    enum { gridSize = ModMatrixPresentation::gridSize };
    enum MenuIds {
            MeshTypes = static_cast<int>(ModMatrixPresentation::MenuKind::MeshTypes)
        ,   WaveshapeTypes = static_cast<int>(ModMatrixPresentation::MenuKind::WaveshapeTypes)
        ,   SpectTypes = static_cast<int>(ModMatrixPresentation::MenuKind::SpectTypes)
        ,   EnvTypes = static_cast<int>(ModMatrixPresentation::MenuKind::EnvTypes)
        ,   VolumeEnvLayers = static_cast<int>(ModMatrixPresentation::MenuKind::VolumeEnvLayers)
        ,   PitchEnvLayers = static_cast<int>(ModMatrixPresentation::MenuKind::PitchEnvLayers)
        ,   ScratchLayers = static_cast<int>(ModMatrixPresentation::MenuKind::ScratchLayers)
        ,   WaveshapeLayers = static_cast<int>(ModMatrixPresentation::MenuKind::WaveshapeLayers)
        ,   HarmMagLayers = static_cast<int>(ModMatrixPresentation::MenuKind::HarmMagLayers)
        ,   HarmPhsLayers = static_cast<int>(ModMatrixPresentation::MenuKind::HarmPhsLayers)
    };

    using Mapping = CycleDsp::ModulationModel::Mapping;

    struct HeaderElement {
        HeaderElement() = default;
        HeaderElement(const String& name, int id) : name(name), id(id) {}

        String name;
        String shortName;
        int id {};
        int rowDim { -1 };
    };

    explicit ModMatrixPanel(SingletonRepo* repo);
    ~ModMatrixPanel() override;
    void init() override;
    void initializeDefaults();
    void refreshPresentation();

    const Array<Mapping>& getMappings();
    const Array<HeaderElement>& getInputs();
    const Array<HeaderElement>& getOutputs();
    ModMatrix& getModMatrix() { return modMatrix; }
    Component* getComponent(int which) override;

    bool isNotInInputs(int id);
    bool isNotInOutputs(int id);
    bool keyPressed(const KeyPress& press) override;
    bool shouldTriggerGlobalUpdate(Slider* slider) override;
    bool shouldTriggerLocalUpdate(Slider* slider) override;
    bool updateDsp(int knobIndex, double knobValue, bool doFurtherUpdate) override;

    float getUtilityValue(int utilityIndex);
    int getMappingOrder(int outputId);
    int indexOfMapping(int inputId, int outputId);
    PopupMenu getInputMenu();
    PopupMenu getOutputMenu(int source);
    String getDimString(int dim);
    String getInputName(int id);
    String getInputShortName(int id);
    String getOutputName(int id);

    void resized() override;
    void selfSize();
    void paint(Graphics& g) override;
    void addDestination(int id, bool update = true);
    void addInput(int id, bool update = true);
    void addToMenu(int id, PopupMenu& menu);
    void buttonClicked(Button* button) override;
    void comboBoxChanged(ComboBox* combobox) override;
    void cycleDimensionMapping(int row, int col);
    void getIds(int row, int col, int& inputId, int& outputId);
    void handleMessage(const Message& message) override;
    void mappingChanged(int mappingIndex, int inputId, int outputId, int oldDim, int newDim);
    void route(float value, int inputId, int voiceIndex = -1);
    void scrollBarMoved(ScrollBar* bar, double newRange) override;
    void setMatrixCell(int inputId, int outputId, int dim);
    void setUtilityValue(int utilityIndex, float value);
    MeshLibrary::GroupLayerPair toLayerIndex(int outputId);

    void writeXML(XmlElement* element) const;
    bool readXML(const XmlElement* element);
    var writeJSON() const;
    bool readJSON(const var& object);
    void setPendingFocusGrab(bool val);

private:
    void timerCallback() override;
    void refreshStructure();
    void refreshUtilities();
    void refreshDiagnostics();
    void commandFinished(bool changed, bool update = true);
    int getOutputStride(int groupId);

    friend class ModMatrix;

    bool pendingFocusGrab {};
    std::uint64_t presentationRevision { std::numeric_limits<std::uint64_t>::max() };
    CycleDsp::ModulationModel::LoadDiagnostics displayedDiagnostics;
    ModMatrixPresentation::Structure presentation;
    Array<Mapping> mappings;
    Array<HeaderElement> inputs;
    Array<HeaderElement> outputs;

    Image lockImage;

    ModMatrix modMatrix;
    Component utilityArea;
    Component sourceArea;
    Component destArea;
    TextButton addInputBtn;
    TextButton addDestBtn;
    TextButton closeButton;
};
