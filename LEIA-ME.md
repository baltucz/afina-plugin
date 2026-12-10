# Afina – correção de afinação (VST3, 64 bits)

Plugin de pitch correction para voz (uma nota por vez), baseado nas
características do KeroVee: Amount, Speed, Tuned, Scale, Midi e MidiMode.
Código 100% original, feito para Windows 64 bits em formato VST3.

## Como gerar o plugin no Visual Studio (uma vez só)

1. **Visual Studio 2022** (a Community é grátis). No instalador, marque a carga de
   trabalho **"Desenvolvimento para desktop com C++"**. Ela já traz o CMake e o Ninja.
2. Extraia esta pasta em um caminho **curto, sem espaços e sem acentos**.
   Exemplo: `C:\Afina`
3. Abra o Visual Studio e escolha **"Abrir uma pasta local"**. Selecione `C:\Afina`.
4. O Visual Studio vai configurar o projeto sozinho e **baixar o JUCE** (precisa de
   internet; leva alguns minutos). Acompanhe pela janela **Saída**. Termina com
   "Configuração do CMake concluída" ou similar.
5. Na barra de cima, confira se a configuração selecionada é **x64 Release**.
6. Menu **Compilar > Compilar Tudo**. A primeira vez leva uns 5 a 10 minutos.
7. Quando terminar, procure a pasta **`Afina.vst3`** dentro de `C:\Afina\out\build`
   (caminho: `x64-release\Afina_artefacts\Release\VST3\Afina.vst3`).
8. Copie a pasta `Afina.vst3` inteira para:
   `C:\Program Files\Common Files\VST3\`
9. No seu DAW, rode "Rescan / Procurar plugins". O Afina aparece como efeito.

## Alternativa: compilar na nuvem (sem instalar nada)

1. Crie uma conta grátis em github.com e um repositório novo (pode ser privado).
2. Na página do repositório vazio, clique em **uploading an existing file**.
3. Abra a pasta `Afina` já extraída, selecione **tudo que está dentro dela**
   (inclusive a pasta `.github`) e arraste para a página. Clique em **Commit changes**.
4. Abra a aba **Actions**. A compilação começa sozinha e leva uns 10 minutos.
5. Quando ficar com o ícone verde, clique nela e baixe **Afina-VST3-win64** em "Artifacts".
6. Extraia o zip e copie a pasta `Afina.vst3` para `C:\Program Files\Common Files\VST3\`.

## Controles

| Controle | O que faz |
|---|---|
| **Tuned** | Liga/desliga a correção |
| **Amount** | Intensidade: 0 % não corrige, 100 % vai direto na nota |
| **Speed** | Rapidez: 100 % é instantâneo (efeito "robô"), valores baixos são mais naturais |
| **Key** | Tônica da escala ou do acorde |
| **Scale** | Escala (Chromatic, Major, Minor…) ou acorde (Major, 7, m7, sus4…) |
| **Midi** | Se ligado, notas MIDI seguradas definem o alvo da afinação |
| **MidiMode** | *Notes*: afina para as notas seguradas. *Root + Scale*: a nota mais grave segurada vira a tônica e vale a escala/acorde escolhido |

O gráfico mostra a altura cantada (cinza) e a corrigida (amarelo). As linhas
claras são as notas permitidas.

## Limites conhecidos

- Funciona com voz/instrumento **monofônico** (uma nota por vez).
- Em alguns trechos o detector pode errar por uma oitava (acontece em qualquer
  detector desse tipo). Passar o áudio por um corte de graves ajuda.
- Latência de cerca de 14 ms, informada ao DAW (a maioria compensa sozinha).
- O MIDI é só de **entrada**. Não gera MIDI de saída.

## Onde mexer depois

- `Source/PitchCorrector.h`: o motor de afinação e a lista de escalas.
- `Source/PluginEditor.h`: cores da interface (bloco `AfinaColours`).
- `CMakeLists.txt`: troque `SeuNome` em `COMPANY_NAME` pelo seu nome.

## Licença do JUCE

O JUCE (biblioteca usada) tem licença própria: AGPLv3 ou licença comercial.
Para uso pessoal não há problema. Se for distribuir o plugin, confira os termos em juce.com/juce-8-licence.
