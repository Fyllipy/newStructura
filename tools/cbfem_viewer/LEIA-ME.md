# cbfem_viewer (A4)

Visualizador de campos do módulo CBFEM. **Ferramenta de desenvolvimento**: não faz parte do aplicativo nem do instalador, e fica desligada por padrão (`-DSTRUCTURA_CBFEM_VIEWER=ON` liga). Só usa o VTK (BSD-3), já presente na construção do aplicativo; não toca em `src/ui/`.

```
cbfem_viewer <arquivo.vtu | fields.pvd | pasta> [--array equivalentPlasticStrain] [--scale 10] [--list] [--png saida.png]
```
- aceita o `.vtu` de um passo, o `fields.pvd` (usa o último passo) ou a pasta do trabalho do `cbfem_host`;
- `--list` mostra pontos, células, versão do esquema e os campos disponíveis;
- `--array` escolhe o campo de célula (`vonMisesMax`, `equivalentPlasticStrain`, `contactPressure`, `utilization`, `connectorForce`...), com a escala em 10 faixas como a legenda do aplicativo;
- `--scale k` desenha a deformada (campo `displacement` vezes k);
- `--png` desenha fora da tela e grava a imagem (usado nos testes), sem abrir janela.

Construção independente: `cmake -S tools/cbfem_viewer -B build-viewer -DVTK_DIR=<pasta do VTK>` e depois `cmake --build build-viewer --config Release`.
Testes: `cbfem_viewer_tests [arquivo.vtu do cbfem_host]` (ou a variável `CBFEM_VIEWER_VTU`); sem o VTU do módulo, o grupo "campos-do-modulo" aparece como NÃO EXECUTADO.
