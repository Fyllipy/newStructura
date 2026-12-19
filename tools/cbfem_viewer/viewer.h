// Visualizador de campos .vtu/.pvd do modulo CBFEM (ferramenta de desenvolvimento).
#pragma once

#include <memory>
#include <string>
#include <vector>

namespace cbfem_viewer {

struct Summary {
    std::string path;                 ///< arquivo .vtu efetivamente lido
    long long points {0}, cells {0};
    double bounds[6] {};
    std::vector<std::string> pointArrays, cellArrays;
    std::string notes;                ///< campo structura.cbfem.notes, se houver
    int schemaVersion {0};            ///< structura.cbfem.fields.version
    std::string error;                ///< vazio = leu
};

/// Aceita um .vtu, um .pvd (usa o ultimo passo) ou uma pasta com fields.pvd.
std::string resolveVtu(const std::string &path, std::string &error);

Summary summarize(const std::string &path);

struct RenderOptions {
    std::string array {"equivalentPlasticStrain"};
    double deformationScale {0.0};    ///< 0 = sem deformada; > 0 multiplica o campo `displacement`
    int width {800}, height {600};
    double azimuth {0.0}, elevation {0.0};   ///< graus, a partir da vista isometrica Z-para-cima
    double zoom {1.0};
    double panX {0.0}, panY {0.0};           ///< deslocamento no plano da vista (fracao do raio do modelo)
};

/// Desenha fora da tela e grava um PNG. Devolve texto vazio se deu certo; senao o motivo. `colored` recebe a fracao de pixels que nao
/// e fundo (prova de que algo foi desenhado).
std::string renderToPng(const std::string &vtuPath, const RenderOptions &options, const std::string &pngPath, double *colored = nullptr);

/// Abre a janela interativa.
std::string showInteractive(const std::string &vtuPath, const RenderOptions &options);

/// Sessao persistente em memoria para renderizacao interativa rapida (sem reler o .vtu nem gravar PNG a cada quadro).
class Session {
public:
    Session();
    ~Session();
    Session(Session &&) noexcept;
    Session &operator=(Session &&) noexcept;

    bool load(const std::string &path, std::string &error);
    bool renderRgba(const RenderOptions &options, std::vector<unsigned char> &rgba, int &outWidth, int &outHeight, std::string &error);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace cbfem_viewer
