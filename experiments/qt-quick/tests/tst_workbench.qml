import QtQuick
import QtQuick.Controls
import QtTest
import "../qml"

TestCase {
    id: testCase

    name: "QtQuickWorkbench"
    when: windowShown

    property var window
    property var workbench
    property var testHost

    Component {
        id: windowComponent

        Main {}
    }

    Component {
        id: workbenchComponent

        Workbench {}
    }

    function control(name) {
        const item = findChild(workbench, name);
        verify(item !== null, "Missing control: " + name);
        return item;
    }

    function typeText(text) {
        for (let i = 0; i < text.length; ++i) {
            keyClick(text.charAt(i));
        }
    }

    function initTestCase() {
        testHost = parent;
    }

    function init() {
        window = createTemporaryObject(windowComponent, null);
        verify(window !== null);
        workbench = findChild(window, "workbench");
        verify(workbench !== null);
        parent = workbench;
        window.show();
        window.requestActivate();
        tryVerify(function() { return window.active; });
        verify(waitForRendering(workbench));
    }

    function cleanup() {
        parent = testHost;
        if (window) {
            window.close();
        }
    }

    function test_orbitSequenceAndReset() {
        const surface = control("surfaceViewport");
        const orbit = control("orbitArea");
        const x = orbit.width * 0.65;
        const y = orbit.height * 0.55;

        mousePress(orbit, x, y, Qt.LeftButton);
        mouseMove(orbit, x + 28, y + 18, 30);
        tryVerify(function() { return surface.yaw > -25 && surface.pitch > 35; });
        const firstYaw = surface.yaw;
        const firstPitch = surface.pitch;
        mouseMove(orbit, x + 56, y + 36, 30);
        tryVerify(function() {
            return surface.yaw > firstYaw && surface.pitch > firstPitch;
        });
        mouseRelease(orbit, x + 56, y + 36, Qt.LeftButton);

        mouseWheel(orbit, x, y, 0, 120);
        tryVerify(function() { return surface.distance < 5.2; });
        mouseWheel(orbit, x, y, 0, 12000);
        tryCompare(surface, "distance", 2);
        mouseWheel(orbit, x, y, 0, -12000);
        tryCompare(surface, "distance", 8);

        mouseClick(control("resetView"));
        tryCompare(surface, "yaw", -25);
        compare(surface.pitch, 35);
        compare(surface.distance, 5.2);
    }

    function test_annotationConsumesDrag() {
        const annotation = control("annotation");
        const surface = control("surfaceViewport");
        const originalX = annotation.x;
        const originalY = annotation.y;
        const originalYaw = surface.yaw;
        const originalPitch = surface.pitch;

        mousePress(annotation, 30, 25, Qt.LeftButton);
        mouseMove(annotation, 54, 39, 30);
        mouseMove(annotation, 78, 53, 30);
        mouseRelease(annotation, 30, 25, Qt.LeftButton);
        tryVerify(function() {
            return annotation.x > originalX && annotation.y > originalY;
        });
        compare(surface.yaw, originalYaw);
        compare(surface.pitch, originalPitch);
    }

    function test_heightAndWireframe() {
        const slider = control("heightSlider");
        const surface = control("surfaceViewport");
        const startX = slider.leftPadding + slider.visualPosition
                     * slider.availableWidth;

        verify(waitForPolish(workbench));
        const beforeImage = grabImage(surface);

        mouseDrag(slider, startX, slider.height / 2,
                  slider.availableWidth * 0.25, 0, Qt.LeftButton);
        tryVerify(function() { return surface.heightScale > 0.8; });
        verify(Math.abs(surface.heightScale - slider.value) < 0.001);
        // Poll captures so the render thread can synchronize the changed uniform.
        tryVerify(function() {
            return !beforeImage.equals(grabImage(surface));
        }, 5000, "Height adjustment must change the rendered surface");
        slider.forceActiveFocus();
        const beforeKey = surface.heightScale;
        keyClick(Qt.Key_Left);
        tryVerify(function() { return surface.heightScale < beforeKey; });

        mouseClick(control("wireframeToggle"));
        tryCompare(surface, "wireframe", true);
        mouseClick(control("wireframeToggle"));
        tryCompare(surface, "wireframe", false);
    }

    function test_textEditingAndKeyboardTraversal() {
        const field = control("nameField");
        mouseClick(field);
        keyClick(Qt.Key_A, Qt.ControlModifier);
        keyClick(Qt.Key_Backspace);
        typeText("Study 02");
        keyClick(Qt.Key_Home);
        keyClick(Qt.Key_Delete);
        keyClick(Qt.Key_End);
        typeText("!");
        compare(field.text, "tudy 02!");
        compare(control("inspector").annotationText, "tudy 02!");
        keyClick(Qt.Key_Tab);
        tryVerify(function() { return control("heightSlider").activeFocus; });
        keyClick(Qt.Key_Tab, Qt.ShiftModifier);
        tryVerify(function() { return field.activeFocus; });
    }

    function test_renderModeAndAnimation() {
        const mode = control("textMode");
        const field = control("nameField");
        const animation = control("animationToggle");
        const surface = control("surfaceViewport");

        mouseClick(mode);
        keyClick(Qt.Key_Down);
        keyClick(Qt.Key_Return);
        tryCompare(mode, "currentIndex", 1);
        compare(workbench.textRendering, Text.QtRendering);
        compare(window.textRendering, workbench.textRendering);
        compare(field.renderType, Text.QtRendering);
        mouseClick(mode);
        keyClick(Qt.Key_Up);
        keyClick(Qt.Key_Return);
        tryCompare(mode, "currentIndex", 0);
        compare(field.renderType, Text.NativeRendering);
        compare(window.textRendering, workbench.textRendering);

        compare(animation.checked, false);
        const initialPhase = surface.phase;
        wait(80);
        compare(surface.phase, initialPhase);
        mouseClick(animation);
        tryVerify(function() { return surface.phase > initialPhase; });
        mouseClick(animation);
        compare(animation.checked, false);
        const stoppedPhase = surface.phase;
        wait(80);
        compare(surface.phase, stoppedPhase);
    }

    function test_embeddedWorkbench() {
        const standaloneImage = grabImage(workbench);
        workbench.visible = false;
        workbench = createTemporaryObject(workbenchComponent, window.contentItem);
        verify(workbench !== null);
        parent = workbench;
        compare(workbench.width, 1200);
        compare(workbench.height, 800);
        verify(waitForRendering(workbench));
        compare(control("annotation").y, 72);
        tryVerify(function() {
            return standaloneImage.equals(grabImage(workbench));
        }, 5000, "Embedding must preserve the standalone scene pixels");

        const field = control("nameField");
        compare(field.font.family, "DejaVu Sans");
        compare(field.font.pixelSize, 13);
        compare(field.palette.text, "#e0e5ea");
        compare(field.palette.base, "#171b20");
        compare(workbench.background.color, "#14171b");
        mouseClick(field);
        keyClick(Qt.Key_End);
        typeText(" embedded");
        compare(control("inspector").annotationText, "Surface study embedded");

        mouseClick(control("textMode"));
        keyClick(Qt.Key_Down);
        keyClick(Qt.Key_Return);
        tryCompare(workbench, "textRendering", Text.QtRendering);
        compare(field.renderType, Text.QtRendering);
        compare(workbench.font.hintingPreference, Font.PreferNoHinting);
        compare(window.textRendering, Text.NativeRendering);
    }

    function test_resizeLayout_data() {
        return [
            { tag: "minimum", windowWidth: 960, windowHeight: 680 },
            { tag: "default", windowWidth: 1200, windowHeight: 800 },
            { tag: "wide", windowWidth: 1440, windowHeight: 900 }
        ];
    }

    function test_resizeLayout(data) {
        window.width = data.windowWidth;
        window.height = data.windowHeight;
        const surface = control("surfaceViewport");
        const inspector = control("inspector");
        const header = control("workbenchHeader");
        const footer = control("workbenchFooter");
        const body = control("workbenchBody");
        tryCompare(workbench, "width", data.windowWidth);
        tryCompare(workbench, "height", data.windowHeight);
        verify(waitForPolish(workbench));
        compare(header.height, 60);
        compare(header.width, workbench.width);
        compare(header.mapToItem(workbench, 0, 0).y, 0);
        compare(footer.height, 32);
        compare(footer.width, workbench.width);
        compare(footer.mapToItem(workbench, 0, 0).y, workbench.height - 32);
        compare(body.x, 24);
        compare(body.y, 84);
        compare(body.width, workbench.width - 48);
        compare(body.height, workbench.height - 140);

        const viewportOrigin = surface.mapToItem(workbench, 0, 0);
        const inspectorOrigin = inspector.mapToItem(workbench, 0, 0);
        verify(surface.width > 500);
        verify(surface.height > 400);
        compare(inspector.width, 300);
        verify(viewportOrigin.x + surface.width < inspectorOrigin.x);
        compare(inspectorOrigin.x + inspector.width, workbench.width - 24);
        compare(inspectorOrigin.y, body.y);
        compare(inspector.height, body.height);

        const field = control("nameField");
        const fieldOrigin = field.mapToItem(inspector, 0, 0);
        compare(Math.round(fieldOrigin.x), 16);
        compare(Math.round(inspector.width - fieldOrigin.x - field.width), 16);
        mouseClick(field);
        keyClick(Qt.Key_End);
        typeText(" resized");
        compare(field.text, "Surface study resized");
    }
}
