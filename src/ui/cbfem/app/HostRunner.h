#pragma once
// Roda o cbfem_host como PROCESSO separado dentro de um Job Object do Windows (Adendo 10, 2.2): cancelar encerra o host e tudo o que ele
// criou, na hora; fechar o aplicativo tambem (KILL_ON_JOB_CLOSE). Tempo limite proprio. O token de direito vai so pelo stdin do host.
#include <QByteArray>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QTimer>

namespace Structura::Cbfem {

class HostRunner final : public QObject
{
    Q_OBJECT
public:
    enum class Outcome { Done, InvalidInput, NotLicensed, OutOfMemory, Internal, Cancelled, TimedOut, StartFailed };
    Q_ENUM(Outcome)

    explicit HostRunner(QObject *parent = nullptr);
    ~HostRunner() override;

    /// `jobFolder`: pasta com input.json (o host grava result.json nela). `hostInput`: bytes do stdin (token + \n); vazio = sem direito.
    /// `requireEntitlement`: passa --require-entitlement (o aplicativo sempre passa; so testes sem licenca usam falso).
    bool start(const QString &hostExecutable, const QString &jobFolder, bool requireEntitlement, const QByteArray &hostInput, int timeoutMs);
    void cancel();
    [[nodiscard]] bool running() const { return m_process && m_process->state() != QProcess::NotRunning; }
    [[nodiscard]] Outcome outcome() const { return m_outcome; }
    [[nodiscard]] int exitCode() const { return m_exitCode; }
    /// Ultimo evento de progresso lido (-1 = nenhum).
    [[nodiscard]] int lastStep() const { return m_step; }
    [[nodiscard]] double lastLoadFactor() const { return m_loadFactor; }
    static QString outcomeText(Outcome outcome);

signals:
    void progress(int step, double loadFactor);
    void statusUpdated(int percent, const QString &stage, const QString &detail);
    void finished(HostRunner::Outcome outcome, int exitCode);

private:
    void onReadyRead();
    void onFinished(int exitCode, QProcess::ExitStatus status);
    void kill(Outcome why);

    QProcess *m_process {nullptr};
    QTimer m_timer;
    void *m_job {nullptr};   // HANDLE do Job Object
    QByteArray m_buffer;
    Outcome m_outcome {Outcome::StartFailed};
    bool m_stopped {false};
    int m_exitCode {-1};
    int m_step {-1};
    double m_loadFactor {0.0};
};

} // namespace Structura::Cbfem
