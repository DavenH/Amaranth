#pragma once

#include <functional>

#include <App/MeshLibrary.h>
#include <App/MeshPresetSaveFile.h>

class Mesh;

template<class MeshType>
class MeshSelectionClient {
public:
    using SaveAction = std::function<MeshPresetSaveFile::Outcome(const String&, const String&)>;

    virtual ~MeshSelectionClient() = default;

    virtual void setCurrentMesh(MeshType* mesh) 	= 0;
    virtual void selectMesh(MeshType* mesh) {
        enterClientLock();
        setCurrentMesh(mesh);
        exitClientLock();
    }
    virtual void previewMesh(MeshType* mesh) 		= 0;
    virtual void previewMeshEnded(MeshType* mesh) 	= 0;
    virtual MeshType* getCurrentMesh() 				= 0;
    virtual int getLayerType()	= 0;
    virtual void enterClientLock() 					= 0;
    virtual void exitClientLock() 					= 0;

    virtual String getDefaultFolder() 				{ return {}; }
    virtual void prepareForPopup() 					{}
    virtual void doubleMesh()						{}
    virtual void doubleMeshAndEndPreview(MeshType* original) {
        enterClientLock();
        doubleMesh();
        exitClientLock();
        if (original != nullptr) {
            previewMeshEnded(original);
        }
    }
    virtual void retirePreview()                     {}
    virtual bool retiresReplacedMesh() const         { return false; }
    virtual bool canPasteMesh(const MeshLibrary&) const { return true; }
    virtual bool copyMesh(MeshLibrary& library) {
        library.copyToClipboard(getCurrentMesh(), getLayerType());
        return true;
    }
    virtual bool pasteMesh(MeshLibrary& library) {
        enterClientLock();
        auto* mesh = getCurrentMesh();
        library.pasteFromClipboardTo(mesh, getLayerType());
        setCurrentMesh(mesh);
        exitClientLock();
        return true;
    }
    virtual SaveAction captureSaveAction() { return {}; }
};
