#include <utility>

#include <QFileInfo>
#include <QPointer>

#include <UI/Presentation/FileMenuPresentation.h>

#include "PresetOpenController.h"

namespace CycleQt {
namespace {

bool sameContext(const PresetOpenController::Context& a, const PresetOpenController::Context& b) {
    return a.identity == b.identity && a.file == b.file;
}

}

PresetOpenController::PresetOpenController(PresetSession& session, QObject* parent) :
        PresetOpenController (session, {}, parent) {
}

PresetOpenController::PresetOpenController(PresetSession& session, SaveStarter save, QObject* parent) :
        QObject        (parent)
    ,   m_session      (session)
    ,   m_save         (std::move(save))
    ,   m_subscription (session.subscribe(*this)) {
    setObjectName(QStringLiteral("presetOpenController"));
}

PresetOpenController::~PresetOpenController() {
    m_opening = true;
    ++m_requestGeneration;
    m_subscription.reset();
    m_request.reset();
}

bool PresetOpenController::closePending() const { return m_request && m_request->kind == Kind::Close; }
bool PresetOpenController::newPending() const { return m_request && m_request->kind == Kind::New; }
bool PresetOpenController::revertPending() const { return m_request && m_request->kind == Kind::Revert; }
QUrl PresetOpenController::pendingFile() const { return m_request ? m_request->file : QUrl(); }

QString PresetOpenController::requestToken() const {
    return m_request ? QString::number(m_request->generation) : QString();
}

QString PresetOpenController::confirmationTitle() const {
    return QString::fromUtf8(revertPending() ? FileMenuPresentation::revertTitle : FileMenuPresentation::saveTitle);
}

QString PresetOpenController::confirmationMessage() const {
    return QString::fromUtf8(revertPending() ? FileMenuPresentation::revertMessage : FileMenuPresentation::saveMessage);
}

QString PresetOpenController::saveActionText() const {
    return QString::fromUtf8(FileMenuPresentation::saveAction(m_session.canSavePresetOverCurrent()));
}

QString PresetOpenController::dontSaveActionText() {
    return QString::fromUtf8(FileMenuPresentation::dontSaveLabel);
}

QString PresetOpenController::cancelActionText() {
    return QString::fromUtf8(FileMenuPresentation::cancelLabel);
}

QString PresetOpenController::revertActionText() {
    return QString::fromUtf8(FileMenuPresentation::revertLabel);
}

bool PresetOpenController::requestOpen(const QUrl& file) { return requestOpen(file, {}); }

bool PresetOpenController::requestOpen(const QUrl& file, Opened onOpened) {
    if (!acceptingRequests()) {
        return false;
    }
    if (!file.isLocalFile() || file.toLocalFile().isEmpty()) {
        return reject(tr("Choose a local Cycle preset file."));
    }
    const auto resolved = QUrl::fromLocalFile(QFileInfo(file.toLocalFile()).absoluteFilePath());
    return begin(Kind::Open, resolved, std::move(onOpened));
}

bool PresetOpenController::requestNew() {
    if (!acceptingRequests()) {
        return false;
    }
    const auto path = m_session.factoryEmptyFile();
    if (path.empty()) {
        return reject(tr("Couldn't find factory preset: Empty"));
    }
    return begin(Kind::New, QUrl::fromLocalFile(QString::fromStdString(path)));
}

bool PresetOpenController::requestRevert() {
    if (!acceptingRequests() || !m_session.modified()) {
        return false;
    }
    const auto context = m_session.captureFileContext();
    if (context.file == juce::File()) {
        return false;
    }
    return begin(Kind::Revert, QUrl::fromLocalFile(QString::fromStdString(context.file.getFullPathName().toStdString())));
}

bool PresetOpenController::requestClose() {
    return acceptingRequests() && begin(Kind::Close, {});
}

bool PresetOpenController::begin(Kind kind, const QUrl& file, Opened onOpened) {
    Request request { kind, file, m_session.captureFileContext(), std::move(onOpened), ++m_requestGeneration };
    m_closeApproval.reset();
    m_error.clear();
    if (kind != Kind::Revert && !m_session.modified()) {
        return execute(std::move(request));
    }
    m_request = std::move(request);
    const auto token = requestToken();
    const QPointer<PresetOpenController> alive(this);
    Q_EMIT stateChanged();
    if (alive && matches(token)) {
        Q_EMIT confirmationRequested(pendingFile(), token);
    }
    return true;
}

bool PresetOpenController::matches(const QString& token) const {
    return m_request && !token.isEmpty() && token == requestToken();
}

bool PresetOpenController::requestSave(const QString& token) {
    if (m_opening || m_waitingForSave || !matches(token) || revertPending()) {
        return false;
    }
    if (!m_save || !m_session.isCurrentFileContext(m_request->context)) {
        cancel(token);
        return false;
    }
    const auto generation = m_request->generation;
    const auto context = m_request->context;
    const auto save = m_save;
    m_waitingForSave = true;
    const QPointer<PresetOpenController> alive(this);
    Q_EMIT stateChanged();
    if (!alive || !matches(token) || !m_waitingForSave) {
        return false;
    }
    if (!m_session.isCurrentFileContext(context)) {
        cancel(token);
        return false;
    }
    const bool accepted = save(context, [alive, generation](std::optional<SavedReceipt> receipt) {
        if (alive) {
            alive->finishSave(generation, std::move(receipt));
        }
    });
    if (alive && !accepted && matches(token) && m_waitingForSave) {
        finishSave(generation, std::nullopt);
    }
    return accepted;
}

void PresetOpenController::finishSave(quint64 generation, std::optional<SavedReceipt> receipt) {
    if (m_opening || !m_request || !m_waitingForSave || m_request->generation != generation) {
        return;
    }
    if (!receipt || !sameContext(receipt->source, m_request->context)
            || !m_session.isCurrentFileContext(receipt->saved) || m_session.modified()) {
        cancel(requestToken());
        return;
    }
    m_request->context = receipt->saved;
    execute(*m_request);
}

bool PresetOpenController::confirmDiscard(const QString& token) { return confirm(token, false); }
bool PresetOpenController::confirmRevert(const QString& token) { return confirm(token, true); }

bool PresetOpenController::confirm(const QString& token, bool reverting) {
    if (m_opening || m_waitingForSave || !matches(token) || reverting != revertPending()) {
        return false;
    }
    if (!m_session.isCurrentFileContext(m_request->context)) {
        cancel(token);
        return false;
    }
    return execute(*m_request);
}

void PresetOpenController::cancel(const QString& token) {
    if (m_opening || !matches(token)) {
        return;
    }
    ++m_requestGeneration;
    const auto retired = std::exchange(m_request, std::nullopt);
    m_waitingForSave = false;
    Q_EMIT stateChanged();
}

// Own the request before retiring m_request, whose value may be the caller's argument.
// NOLINTNEXTLINE(performance-unnecessary-value-param)
bool PresetOpenController::execute(Request request) {
    const auto retired = std::exchange(m_request, std::nullopt);
    m_waitingForSave = false;
    return request.kind == Kind::Close ? approveClose(request) : openFile(request);
}

bool PresetOpenController::approveClose(const Request& request) {
    const auto token = QString::number(request.generation);
    m_closeApproval = CloseApproval { request.context, request.generation };
    const QPointer<PresetOpenController> alive(this);
    Q_EMIT stateChanged();
    if (!alive || !isCloseApproved(token)) {
        return false;
    }
    Q_EMIT closeApproved(token);
    return true;
}

bool PresetOpenController::isCloseApproved(const QString& token) const {
    return m_closeApproval && !token.isEmpty() && token == QString::number(m_closeApproval->generation)
            && m_closeApproval->generation == m_requestGeneration && acceptingRequests()
            && m_session.isCurrentFileContext(m_closeApproval->context);
}

bool PresetOpenController::consumeCloseApproval(const QString& token) {
    const bool accepted = isCloseApproved(token);
    if (m_closeApproval && token == QString::number(m_closeApproval->generation)) {
        m_closeApproval.reset();
    }
    return accepted;
}

bool PresetOpenController::openFile(const Request& request) {
    PresetSession& session = m_session;
    const QPointer<PresetOpenController> alive(this);
    m_opening = true;
    Q_EMIT stateChanged();
    if (!alive) {
        return false;
    }
    if (request.generation != m_requestGeneration || !session.isCurrentFileContext(request.context)) {
        m_opening = false;
        Q_EMIT stateChanged();
        return false;
    }
    const bool opened = session.open(request.file.toLocalFile().toStdString());
    if (!alive) {
        return opened;
    }
    if (opened) {
        if (request.onOpened) {
            request.onOpened();
        }
        if (alive) {
            Q_EMIT presetOpened(request.file);
        }
    } else {
        m_error = QString::fromStdString(session.error());
        const auto message = m_error;
        Q_EMIT errorOccurred(message);
    }
    if (alive) {
        m_opening = false;
        Q_EMIT stateChanged();
    }
    return opened;
}

bool PresetOpenController::reject(const QString& message) {
    m_error = message;
    const QPointer<PresetOpenController> alive(this);
    Q_EMIT stateChanged();
    if (alive) {
        Q_EMIT errorOccurred(message);
    }
    return false;
}

void PresetOpenController::sessionChanged(unsigned changes) {
    const bool retiredApproval = m_closeApproval
            && (changes & (PresetSession::DocumentChanged | PresetSession::EditStateChanged)) != 0;
    if (retiredApproval) {
        m_closeApproval.reset();
    }
    if (m_request && (!m_waitingForSave || (changes & PresetSession::DocumentChanged) != 0)
            && !m_session.isCurrentFileContext(m_request->context)) {
        cancel(requestToken());
    } else if (retiredApproval) {
        Q_EMIT stateChanged();
    }
}

}
