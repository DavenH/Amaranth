#include <optional>
#include <utility>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QMetaObject>
#include <QTimer>

#include <App/CycleEngineBootstrap.h>
#include <App/CycleTransport.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <UI/Presentation/PlaybackPresentation.h>
#include <Util/CycleEnums.h>

#include "PlaybackModel.h"
#include "GraphicProductsModel.h"
#include "KeyboardPanelModel.h"
#include "WaveformViewportModel.h"

namespace CycleQt {
namespace {

// Detached accepted work follows the engine's existing load generation, not the
// lifetime of a widget or a file path. The three borrowed services share engine
// lifetime; no document access occurs after either weak service has expired.
class PlaybackDelivery final {
public:
    PlaybackDelivery(MeshLibrary& library, CycleMorphDocument& morph, Document& document) :
            library    (&library)
        ,   morph      (&morph)
        ,   document   (&document)
        ,   generation (library.getLoadGeneration()) {}

    template<typename Operation>
    void post(Operation operation) const {
        auto* application = QCoreApplication::instance();
        Q_ASSERT(application != nullptr);
        if (application != nullptr) {
            QMetaObject::invokeMethod(application, [ticket = *this, operation = std::move(operation)] {
                if (ticket.current()) {
                    operation();
                }
            }, Qt::QueuedConnection);
        }
    }

private:
    bool current() const {
        auto* retainedLibrary = library.get();
        return morph.get() != nullptr && retainedLibrary != nullptr
                && retainedLibrary->getLoadGeneration() == generation
                && document->isCurrentFileContext(document->captureFileContext());
    }

    juce::WeakReference<MeshLibrary> library;
    juce::WeakReference<CycleMorphDocument> morph;
    Document* document;
    std::uint64_t generation;
};

}

// A command retains this core/host pair through synchronous MIDI callbacks. Qt
// notifications and morph deliveries are posted until the core stack unwinds.
class PlaybackModel::HostState final : public CycleTransport::Host {
public:
    HostState(SingletonRepo& repo, PlaybackModel& owner) :
            owner     (&owner)
        ,   transport (repo, *this) {
        QObject::connect(&main, &QTimer::timeout, &owner, [this] { elapsedTick(CycleTransport::Timer::Main); });
        QObject::connect(&release, &QTimer::timeout, &owner, [this] { elapsedTick(CycleTransport::Timer::Release); });
        main.setTimerType(Qt::PreciseTimer);
        release.setTimerType(Qt::PreciseTimer);
    }

    int auditionKey() const override {
        return owner && owner->m_keyboard ? owner->m_keyboard->auditionKey() : -1;
    }
    void updatePrimarySlider(float position) override {
        if (owner && !reflectingDocument) {
            owner->m_morph.acceptControlValue(owner->m_morph.snapshot().primaryAxis, position,
                                              owner->m_morphSubscription.get());
            owner->m_observedMorph = owner->m_morph.snapshot();
        }
    }
    void publishPosition() override {
        updatePrimarySlider(transport.progress());
        if (owner) {
            owner->postPosition();
        }
    }
    void setPlayingState(bool) override {
        if (owner) {
            owner->queuePublish();
        }
    }
    void setTimer(CycleTransport::Timer timer, bool running) override {
        auto& clockTimer = timer == CycleTransport::Timer::Main ? main : release;
        if (running) {
            clockTimer.start(CycleTransport::timerIntervalMilliseconds);
        } else {
            clockTimer.stop();
        }
    }
    void startClock() override { clock.start(); }
    void initialTick() override { elapsedTick(CycleTransport::Timer::Main); }
    void repaintEnvelope() override {
        if (owner) {
            owner->queuePublish();
        }
    }
    void elapsedTick(CycleTransport::Timer timer) {
        if (!owner) {
            return;
        }
        const auto held = owner->m_host;
        const auto alive = owner;
        const float delta = clock.isValid() ? float(double(clock.nsecsElapsed()) * 1.0e-9) : 0.f;
        clock.start();
        transport.tick(timer, delta);
        if (alive) {
            alive->queuePublish();
        }
    }

    QPointer<PlaybackModel> owner;
    CycleTransport transport;
    QTimer main;
    QTimer release;
    QElapsedTimer clock;
    bool reflectingDocument {};
};

PlaybackModel::PlaybackModel(CycleEngineBootstrap& engine, PresetSession& session, KeyboardPanelModel& keyboard,
                             GraphicProductsModel& products, QObject* parent) :
        QObject         (parent)
    ,   m_settings      (engine.repository().get<Settings>("Settings"))
    ,   m_library       (engine.repository().get<MeshLibrary>("MeshLibrary"))
    ,   m_document      (engine.repository().get<Document>("Document"))
    ,   m_morph         (engine.morphDocument())
    ,   m_observedMorph (m_morph.snapshot())
    ,   m_host          (std::make_shared<HostState>(engine.repository(), *this))
    ,   m_snapshot      (std::make_shared<const PlaybackSnapshot>())
    ,   m_keyboard      (&keyboard)
    ,   m_products      (&products) {
    setObjectName(QStringLiteral("playbackModel"));
    m_morphSubscription = m_morph.subscribe(*this, this);
    m_sessionSubscription = session.subscribe(*this);
    m_document.addListener(this);
    connect(&keyboard, &QObject::destroyed, this, [this] { retire(); });
    connect(&products, &QObject::destroyed, this, [this] { retire(); });
    const std::weak_ptr<HostState> host = m_host;
    products.setDisplayProgressSource(*this, [host]() -> std::optional<float> {
        const auto locked = host.lock();
        if (!locked || !locked->owner) {
            return std::nullopt;
        }
        return locked->transport.progress();
    });
    publish();
}

PlaybackModel::~PlaybackModel() {
    if (m_products) {
        m_products->clearDisplayProgressSource(*this);
    }
    m_document.removeListener(this);
    m_sessionSubscription.reset();
    m_morphSubscription.reset();
    m_host->owner = nullptr;
    m_host->transport.retire();
}

bool PlaybackModel::available() const {
    return !m_loading && m_keyboard && m_products && m_settings.getGlobalSettingValue(AppSettings::DrawWave) == 0;
}

QString PlaybackModel::unavailableReason() const {
    if (available()) {
        return {};
    }
    return m_settings.getGlobalSettingValue(AppSettings::DrawWave) != 0
            ? tr("Sample playback is unavailable in the native frontend.")
            : tr("Playback is unavailable while the instrument is loading.");
}

void PlaybackModel::publish() {
    const auto host = m_host;
    auto next = std::make_shared<PlaybackSnapshot>();
    next->progress = host->transport.progress();
    next->depth = m_morph.getPrimaryViewDepth();
    next->envelopePosition = host->transport.envelopePosition();
    next->positionRevision = m_positionRevision;
    next->playing = host->transport.isPlaying();
    next->available = available();
    next->mainTimer = host->transport.isTimerRunning(CycleTransport::Timer::Main);
    next->releaseTimer = host->transport.isTimerRunning(CycleTransport::Timer::Release);
    m_snapshot = std::move(next);
    Q_EMIT changed();
}

void PlaybackModel::queuePublish() {
    if (!m_publishQueued) {
        m_publishQueued = true;
        QMetaObject::invokeMethod(this, [this] {
            m_publishQueued = false;
            publish();
        }, Qt::QueuedConnection);
    }
}

void PlaybackModel::postPosition() {
    ++m_positionRevision;
    const auto products = m_products;
    // Quiet control acceptance posts its document publication first. Both
    // accepted effects survive origin deletion and retire on actual source load.
    PlaybackDelivery(m_library, m_morph, m_document).post([products] {
        if (products) {
            products->requestPlaybackPosition();
        }
    });
    queuePublish();
}

void PlaybackModel::post(CycleMorphDocument::Publication publication) {
    PlaybackDelivery(m_library, m_morph, m_document).post([publication = std::move(publication)] {
        publication.deliver();
    });
}

bool PlaybackModel::startPlayback() {
    if (!available()) {
        return false;
    }
    const auto host = m_host;
    const QPointer<PlaybackModel> alive(this);
    const bool started = host->transport.startPlayback();
    if (alive) {
        publish();
    }
    return started;
}

void PlaybackModel::stopPlayback() {
    const auto host = m_host;
    const QPointer<PlaybackModel> alive(this);
    if (available()) {
        host->transport.stopPlayback();
    } else {
        host->transport.retire();
    }
    if (alive) {
        publish();
    }
}

bool PlaybackModel::togglePlayback() {
    if (!available()) {
        return false;
    }
    const auto host = m_host;
    const QPointer<PlaybackModel> alive(this);
    host->transport.togglePlayback();
    if (alive) {
        publish();
    }
    return host->transport.isPlaying();
}

void PlaybackModel::rewind() {
    if (available()) {
        const auto host = m_host;
        const QPointer<PlaybackModel> alive(this);
        host->transport.resetPlayback(true);
        if (alive) {
            publish();
        }
    }
}

void PlaybackModel::toEnd() { setProgress(1.0); }

void PlaybackModel::setProgress(double position, bool updateMorphPanel) {
    if (available() && qIsFinite(position)) {
        const auto host = m_host;
        const QPointer<PlaybackModel> alive(this);
        {
            const juce::ScopedValueSetter<bool> reflecting(
                    host->reflectingDocument, host->reflectingDocument || !updateMorphPanel);
            host->transport.setProgress(float(position), updateMorphPanel);
        }
        if (alive) {
            publish();
        }
    }
}

void PlaybackModel::pointer(int localX, Qt::MouseButtons buttons) {
    if (!available() || !m_waveformViewport) {
        return;
    }
    const auto view = m_waveformViewport->snapshot();
    if (!view || view->bounds.width <= 0) {
        return;
    }
    const auto position = PlaybackPresentation::pointerPosition(localX, view->bounds, view->zoom);
    const auto edit = PlaybackPresentation::pointerEdit(buttons.testFlag(Qt::LeftButton),
            buttons.testFlag(Qt::RightButton), buttons.testFlag(Qt::MiddleButton),
            position, float(progress()), float(depth()));
    if (edit.action == PlaybackPresentation::PointerAction::Position) {
        setProgress(edit.value);
    } else if (edit.action == PlaybackPresentation::PointerAction::Depth) {
        m_morph.setViewDepth(m_morph.snapshot().primaryAxis, edit.value, m_morphSubscription.get());
        publish();
    }
}

void PlaybackModel::zoom(bool attack) {
    if (!available()) {
        return;
    }
    const QPointer<PlaybackModel> alive(this);
    const auto epoch = m_epoch;
    m_morph.setViewDepth(m_morph.snapshot().primaryAxis,
            PlaybackPresentation::zoomDepth(attack, float(depth())), m_morphSubscription.get());
    setProgress(0.0);
    if (!alive || m_epoch != epoch) {
        return;
    }
    const auto waveform = m_waveformViewport;
    const auto spectrum = m_spectrumViewport;
    const auto envelope = m_envelopeViewport;
    if (waveform) {
        attack ? waveform->zoomToAttack() : waveform->zoomToFull();
    }
    if (!alive || m_epoch != epoch || !waveform || waveform != m_waveformViewport) {
        return;
    }
    if (spectrum && spectrum == m_spectrumViewport) {
        if (!attack) {
            spectrum->zoomToFull();
        }
        if (alive && m_epoch == epoch && spectrum && spectrum == m_spectrumViewport
                && waveform && waveform == m_waveformViewport) {
            spectrum->copyHorizontalZoom(waveform);
        }
    }
    if (alive && m_epoch == epoch && waveform && waveform == m_waveformViewport
            && envelope && envelope == m_envelopeViewport) {
        attack ? envelope->zoomToAttack() : envelope->zoomToFull();
    }
}

void PlaybackModel::zoomToAttack() { zoom(true); }
void PlaybackModel::zoomToFull() { zoom(false); }

WaveformViewportModel* PlaybackModel::waveformViewport() const { return m_waveformViewport; }
WaveformViewportModel* PlaybackModel::spectrumViewport() const { return m_spectrumViewport; }
WaveformViewportModel* PlaybackModel::envelopeViewport() const { return m_envelopeViewport; }

void PlaybackModel::setWaveformViewport(WaveformViewportModel* viewport) {
    if (m_waveformViewport != viewport) {
        m_waveformViewport = viewport;
        Q_EMIT viewportsChanged();
    }
}
void PlaybackModel::setSpectrumViewport(WaveformViewportModel* viewport) {
    if (m_spectrumViewport != viewport) {
        m_spectrumViewport = viewport;
        Q_EMIT viewportsChanged();
    }
}
void PlaybackModel::setEnvelopeViewport(WaveformViewportModel* viewport) {
    if (m_envelopeViewport != viewport) {
        m_envelopeViewport = viewport;
        Q_EMIT viewportsChanged();
    }
}

void PlaybackModel::retire() {
    ++m_epoch;
    const auto host = m_host;
    const QPointer<PlaybackModel> alive(this);
    host->transport.retire();
    if (alive) {
        publish();
    }
}

void PlaybackModel::documentAboutToLoad() {
    m_loading = true;
    retire();
}
void PlaybackModel::documentHasLoaded() {}

void PlaybackModel::sessionChanged(unsigned changes) {
    if ((changes & PresetSession::DocumentChanged) != 0) {
        m_loading = false;
        m_observedMorph = m_morph.snapshot();
        publish();
    } else if (m_settings.getGlobalSettingValue(AppSettings::DrawWave) != 0) {
        retire();
    }
}

void PlaybackModel::morphChanged(const CycleMorphDocument::Change& change) {
    if (change.quietControl) {
        return;
    }
    if (change.snapshot.generation < m_observedMorph.generation) {
        return;
    }
    const auto previous = m_observedMorph;
    m_observedMorph = change.snapshot;
    if (m_loading) {
        return;
    }
    const auto host = m_host;
    const QPointer<PlaybackModel> alive(this);
    {
        // The document already accepted this coordinate. C1's control projection
        // keeps its display-only float echo separate from the authored double;
        // Qt's bound slider likewise needs no second acceptance here.
        const juce::ScopedValueSetter<bool> reflecting(host->reflectingDocument, true);
        if (change.snapshot.primaryAxis != previous.primaryAxis) {
            host->transport.setXAndUpdate(float(change.snapshot.value(change.snapshot.primaryAxis)));
        } else if (!change.fromRestore && change.snapshot.primaryPositionChangedFrom(previous)) {
            host->transport.setProgress(float(change.snapshot.value(change.snapshot.primaryAxis)), false);
        }
    }
    if (alive) {
        publish();
    }
}

}
