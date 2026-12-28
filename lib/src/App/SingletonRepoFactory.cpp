#include "SingletonRepo.h"

#include "DocumentLibrary.h"
#include "Transforms.h"
#include "../Curve/Mesh/PathRepo.h"
#include "../Design/Updating/Updater.h"
#include "../UI/MiscGraphics.h"

void SingletonRepo::instantiate() {
    if (hasInstantiated) {
        return;
    }
    // Runtime and legacy composition are alternative construction roots. Adding
    // presentation after runtime initialization would change tied-init ordering.
    jassert(!hasRuntimeServices);

    add(new MiscGraphics(this), -500);
    instantiateRuntimeStorage();
    add(new Transforms(this), -100);
    add(new Updater(this), -1);
    instantiateRuntimeDocument();
    add(new PathRepo(this));
    instantiateRuntimeHistory();
    add(new DocumentLibrary(this));

    hasRuntimeServices = true;
    hasInstantiated = true;
}
