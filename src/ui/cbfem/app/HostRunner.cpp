#include "HostRunner.h"

#include <QJsonDocument>
#include <QJsonObject>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace Structura::Cbfem {

HostRunner::HostRunner(QObject *parent) : QObject(parent)
{
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, [this] { kill(Outcome::TimedOut); });
}

HostRunner::~HostRunner()
{
    if (m_process && m_process->state() != QProcess::NotRunning) {
        m_process->disconnect(this);
        kill(Outcome::Cancelled);
        m_process->waitForFinished(2000);
    }
    if (m_job) {
        CloseHandle(static_cast<HANDLE>(m_job));   // KILL_ON_JOB_CLOSE: nada fica para tras
    }
}

QString HostRunner::outcomeText(Outcome o)
{
    switch (o) {
    case Outcome::Done: return QStringLiteral("concluído");
    case Outcome::InvalidInput: return QStringLiteral("entrada inválida");
    case Outcome::NotLicensed: return QStringLiteral("sem direito de uso do módulo");
    case Outcome::OutOfMemory: return QStringLiteral("memória insuficiente para o limite pedido");
    case Outcome::Internal: return QStringLiteral("erro interno do cálculo");
    case Outcome::Cancelled: return QStringLiteral("cancelado");
    case Outcome::TimedOut: return QStringLiteral("tempo esgotado");
    case Outcome::StartFailed: return QStringLiteral("não foi possível iniciar o cálculo");
    }
    return {};
}

bool HostRunner::start(const QString &hostExecutable, const QString &jobFolder, bool requireEntitlement, const QByteArray &hostInput, int timeoutMs)
{
    if (running()) {
        return false;
    }
    if (m_job) {
        CloseHandle(static_cast<HANDLE>(m_job));
        m_job = nullptr;
    }
    delete m_process;
    m_process = new QProcess(this);
    m_buffer.clear();
    m_stopped = false;
    m_step = -1;
    m_exitCode = -1;
    m_outcome = Outcome::StartFailed;

    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    if (!job) {
        return false;
    }
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits {};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof limits);
    m_job = job;

    QStringList arguments {QStringLiteral("--job"), jobFolder};   // lista de argumentos: nada e concatenado em linha de comando
    if (requireEntitlement) {
        arguments << QStringLiteral("--require-entitlement");
    }
    connect(m_process, &QProcess::readyReadStandardOutput, this, &HostRunner::onReadyRead);
    connect(m_process, &QProcess::finished, this, &HostRunner::onFinished);
    m_process->start(hostExecutable, arguments);
    if (!m_process->waitForStarted(5000)) {
        return false;
    }
    // o processo ja existe: entra no job (o host nao cria filhos antes disso)
    HANDLE handle = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE, static_cast<DWORD>(m_process->processId()));
    if (handle) {
        AssignProcessToJobObject(job, handle);
        CloseHandle(handle);
    }
    if (!hostInput.isEmpty()) {
        m_process->write(hostInput);
    }
    m_process->closeWriteChannel();
    if (timeoutMs > 0) {
        m_timer.start(timeoutMs);
    }
    return true;
}

void HostRunner::kill(Outcome why)
{
    if (!m_process || m_process->state() == QProcess::NotRunning) {
        return;
    }
    m_stopped = true;
    m_outcome = why;
    m_timer.stop();
    if (m_job) {
        TerminateJobObject(static_cast<HANDLE>(m_job), 1);   // o host e o que ele tenha criado
    }
    m_process->kill();
}

void HostRunner::cancel()
{
    kill(Outcome::Cancelled);
}

void HostRunner::onReadyRead()
{
    m_buffer += m_process->readAllStandardOutput();
    int newline;
    while ((newline = m_buffer.indexOf('\n')) >= 0) {
        const QByteArray line = m_buffer.left(newline);
        m_buffer.remove(0, newline + 1);
        const QJsonObject o = QJsonDocument::fromJson(line).object();
        const QString phase = o.value(QLatin1String("phase")).toString();
        if (phase.isEmpty()) {
            continue;
        }
        int pct = o.contains(QLatin1String("percent")) ? qBound(0, o.value(QLatin1String("percent")).toInt(), 100) : -1;
        QString stage = o.value(QLatin1String("stage")).toString();
        QString detail = o.value(QLatin1String("detail")).toString();
        if (phase == QLatin1String("solve")) {
            m_step = o.value(QLatin1String("step")).toInt();
            m_loadFactor = o.value(QLatin1String("loadFactor")).toDouble();
            emit progress(m_step, m_loadFactor);
            if (pct < 0) {
                pct = qBound(15, 15 + m_step * 5, 90);
            }
            if (stage.isEmpty()) {
                stage = QStringLiteral("Resolvendo análise não linear");
            }
            if (detail.isEmpty()) {
                detail = QStringLiteral("Passo %1 · fator de carga %2").arg(m_step).arg(m_loadFactor, 0, 'f', 4);
            }
        } else if (phase == QLatin1String("start")) {
            if (pct < 0) pct = 5;
            if (stage.isEmpty()) stage = QStringLiteral("Preparando modelo");
        } else if (phase == QLatin1String("mesh")) {
            if (pct < 0) pct = 12;
            if (stage.isEmpty()) stage = QStringLiteral("Gerando malha");
        } else if (phase == QLatin1String("write")) {
            if (pct < 0) pct = 95;
            if (stage.isEmpty()) stage = QStringLiteral("Gravando resultados");
        } else if (phase == QLatin1String("done")) {
            if (pct < 0) pct = 100;
            if (stage.isEmpty()) stage = QStringLiteral("Concluído");
        }
        emit statusUpdated(std::max(0, pct), stage, detail);
    }
}

void HostRunner::onFinished(int exitCode, QProcess::ExitStatus status)
{
    m_timer.stop();
    m_exitCode = exitCode;
    if (!m_stopped) {
        if (status == QProcess::CrashExit) {
            m_outcome = Outcome::Internal;
        } else {
            switch (exitCode) {
            case 0: m_outcome = Outcome::Done; break;
            case 2: m_outcome = Outcome::InvalidInput; break;
            case 3: m_outcome = Outcome::NotLicensed; break;
            case 4: m_outcome = Outcome::OutOfMemory; break;
            default: m_outcome = Outcome::Internal; break;
            }
        }
    }
    emit finished(m_outcome, exitCode);
}

} // namespace Structura::Cbfem
