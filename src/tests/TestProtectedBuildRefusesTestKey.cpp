// So compilado no build PROTEGIDO (STRUCTURA_DEV_BUILD=OFF): a chave de teste por variavel de ambiente nao abre nada sem sessao licenciada.
// A chave e sorteada a cada execucao e o "solver" e um bloco qualquer cifrado aqui mesmo: nada depende de chave ou arquivo do repositorio.
#include <QtTest/QtTest>
#include <QRandomGenerator>
#include <QTemporaryDir>

#include "dll_cipher.h"
#include "license_client.h"
#include "solver_security.h"

#include <cstring>
#include <string>
#include <vector>

#if defined(STRUCTURA_DEV_BUILD)
#error "este teste existe apenas para o build protegido"
#endif

using namespace structura_license;

class TestProtectedBuildRefusesTestKey : public QObject
{
    Q_OBJECT

private:
    uint8_t m_key[32] {};
    std::string m_keyHex;
    std::vector<uint8_t> m_plain;
    std::vector<uint8_t> m_encrypted;
    QTemporaryDir m_dir;
    std::string m_path;

private slots:
    void initTestCase()
    {
        for (auto &byte : m_key) {
            byte = static_cast<uint8_t>(QRandomGenerator::system()->bounded(256));
        }
        const QByteArray hex = QByteArray(reinterpret_cast<const char *>(m_key), 32).toHex();
        m_keyHex = hex.toStdString();
        QVERIFY(qputenv("STRUCTURA_TEST_DLL_KEY", hex));
        m_plain.assign(4096, 0x5A);
        QVERIFY(EncryptDllBuffer(m_plain.data(), m_plain.size(), m_key, m_encrypted));
        QVERIFY(m_dir.isValid());
        const QString path = m_dir.filePath(QStringLiteral("solver.enc"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(reinterpret_cast<const char *>(m_encrypted.data()), static_cast<qint64>(m_encrypted.size())), static_cast<qint64>(m_encrypted.size()));
        file.close();
        m_path = path.toUtf8().toStdString();
    }

    // controle: a chave sorteada de fato abre o arquivo; sem isto a recusa abaixo nao provaria nada
    void theKeyReallyOpensTheFile()
    {
        std::vector<uint8_t> out;
        QVERIFY(DecryptDllInMemory(m_encrypted.data(), m_encrypted.size(), m_key, out));
        QVERIFY(out == m_plain);
    }

    void offlineSessionNeverGetsAKeyFromTheEnvironment()
    {
        for (const bool withSessionKey : {false, true}) {
            ClientSession session;   // online = false
            if (withSessionKey) {
                session.dllKey = m_keyHex;
            }
            uint8_t derived[32] {};
            QVERIFY(!DeriveDllSessionKey(session, derived));
            std::vector<uint8_t> out;
            QVERIFY(!DecryptDllFileInMemory(m_path, session, out));
            QVERIFY(out.empty());
            const ScopedDecryptedDll library = LoadEncryptedDll(m_path, session);
            QVERIFY(!library.ok);
            QVERIFY(library.handle == nullptr);
            QCOMPARE(QString::fromStdString(library.errorMessage), QStringLiteral("INVALID_SESSION"));
        }
    }

    void theEnvironmentDoesNotCancelThePenaltyWithoutKeystone()
    {
        QVERIFY(solver_sec::computeKeystonePoison(0, nullptr) > 0.0);
    }
};

QTEST_APPLESS_MAIN(TestProtectedBuildRefusesTestKey)
#include "TestProtectedBuildRefusesTestKey.moc"
