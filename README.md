# BitHero

**Jogo musical com sensores de toque, matriz de LEDs e reprodução de MP3 na BitDogLab.**

O BitHero é um sistema embarcado inspirado na dinâmica de jogos como Guitar Hero, desenvolvido na disciplina **EA801 — Laboratório de Projetos de Sistemas Embarcados**, da Faculdade de Engenharia Elétrica e de Computação da **Unicamp**, no segundo semestre de 2026. O jogador acompanha notas coloridas que descem pela matriz de LEDs e aciona os sensores correspondentes quando elas chegam à última linha, buscando executar cada ação no ritmo da música.

A Raspberry Pi Pico W coordena as entradas, a animação, a pontuação e a comunicação com o DFPlayer Mini, responsável pela reprodução dos arquivos MP3. A versão final conta com três níveis de dificuldade, quatro sensores capacitivos, duas placas de circuito impresso e pausa automática para correção: ao errar, o jogador precisa executar a combinação indicada antes de continuar, sem apagar a falha ou receber pontos pela correção.

**Autores:** Giovanna Ogata Pedrassani — RA 221085; Hiago Paes Silva — RA 193354.  
**Instituição:** FEEC — Universidade Estadual de Campinas.  
**Repositório:** [HiaPaes/BitHero](https://github.com/HiaPaes/BitHero).

## Sumário

- [Descrição e objetivos](#descrição-e-objetivos)
- [Evolução do projeto](#evolução-do-projeto)
- [Interface e controles](#interface-e-controles)
- [Níveis e músicas](#níveis-e-músicas)
- [Como jogar](#como-jogar)
- [Pontuação e resultados](#pontuação-e-resultados)
- [Hardware e ligações](#hardware-e-ligações)
- [PCBs e suporte 3D](#pcbs-e-suporte-3d)
- [Sincronismo e pausa](#sincronismo-e-pausa)
- [Organização dos códigos e arquivos de compilação](#organização-dos-códigos-e-arquivos-de-compilação)
- [Preparação e compilação](#preparação-e-compilação)
- [Arquivos de áudio](#arquivos-de-áudio)
- [Testes e resultados obtidos](#testes-e-resultados-obtidos)
- [Dificuldades e diagnóstico](#dificuldades-e-diagnóstico)
- [Limitações e continuidade](#limitações-e-continuidade)
- [Referências](#referências)

## Descrição e objetivos

O projeto integra aquisição de entradas digitais, comunicação serial, controle de LEDs e processamento temporal em uma aplicação interativa. Seu objetivo é relacionar três acontecimentos: a reprodução da música, a chegada visual da nota à região de acerto e o instante em que o jogador toca os sensores. A avaliação dessa relação determina os acertos, as falhas e a pontuação da partida.

As notas são programadas previamente em uma tabela associada a cada música, que estabelece seus instantes e as combinações exigidas. O sistema não reconhece automaticamente as notas do MP3, por isso a gravação utilizada precisa corresponder à tabela preparada para ela. A dificuldade varia pela sequência de ações, pela presença de notas duplas, pela quantidade de sensores utilizados e pela tolerância temporal dos acertos.

Entre as funcionalidades implementadas estão a navegação pelo OLED, a seleção de dificuldade, o retorno visual pelo LED RGB, a contagem de acertos consecutivos, a pausa manual e a pausa por erro. Nesta última, a música e a progressão da partida aguardam a correção, permitindo repetir a ação sem confundir essa repetição com um acerto na primeira tentativa.

## Evolução do projeto

### Primeira etapa — Recursos da BitDogLab

A versão inicial foi desenvolvida em MicroPython e utilizava os componentes da própria placa. O joystick selecionava a trilha, o botão A funcionava como palhetada, o buzzer reproduzia a melodia de **Brilha Brilha Estrelinha** e a matriz apresentava as notas, enquanto o OLED e os LEDs informavam o estado da partida. Essa etapa estabeleceu a mecânica de acerto na última linha, a pontuação e o acompanhamento do desempenho.

### Segunda etapa — Sensores e áudio externo

A integração de sensores capacitivos TTP223 e do DFPlayer Mini ampliou as possibilidades de interação e permitiu reproduzir músicas em MP3 por um alto-falante. O desenvolvimento passou para C com o Pico SDK, buscando maior controle da execução e dos recursos de hardware; a melhoria do sincronismo também exigiu reorganizar as tarefas, registrar as entradas por interrupção e utilizar uma referência de tempo comum.

Os ensaios do módulo de áudio forneceram uma latência média de aproximadamente **42,75 ms** entre o comando de reprodução e a mudança do sinal BUSY. Esse resultado orientou a antecipação do comando de início, buscando compensar o tempo de resposta do DFPlayer e alinhar a música à apresentação das notas.

### Etapa final — Níveis, correção e montagem

A versão final consolidou os níveis Fácil, Médio e Difícil, ampliou o repertório e introduziu a pausa automática para correção da jogada. Em relação à proposta inicial de combinações triplas, foi adotado um quarto sensor no nível Difícil, mantendo combinações de até dois sensores por evento.

Os periféricos foram organizados em duas PCBs montadas e testadas, uma para os sensores e outra para o áudio. Também foram desenvolvidas peças de apoio em 3D, permanecendo uma delas como pendência de acabamento e avaliação do encaixe, da proteção das conexões e da estabilidade durante o uso.

## Interface e controles

O OLED apresenta o menu principal, a escolha da dificuldade, a confirmação da música, os créditos e os indicadores da partida. As fotos abaixo mostram as telas de navegação do protótipo.

<p align="center">
  <img src="menu_principal.jpeg" width="29%" alt="Menu principal com Jogar e Créditos">
  <img src="menu_dificuldade.jpeg" width="29%" alt="Seleção dos níveis Fácil, Médio e Difícil">
  <img src="menu_creditos.jpeg" width="29%" alt="Créditos com os nomes dos autores">
</p>

*Da esquerda para a direita: menu principal, seleção de dificuldade e créditos.*

| Controle | Função |
|---|---|
| Joystick, eixo vertical | Navegar pelas opções; retornar ao centro antes de selecionar outra opção |
| Botão A | Confirmar, iniciar a partida e retomar uma pausa manual |
| Botão B | Voltar ou encerrar a rodada |
| Botão C externo ou clique do joystick | Solicitar pausa manual; também permite retomar essa pausa |
| Sensores capacitivos | Executar as notas e as combinações solicitadas |

O botão C corresponde a uma entrada externa prevista no firmware, não a um botão presente em todas as revisões da BitDogLab. O clique do joystick oferece outra forma de acionar a pausa manual.

## Níveis e músicas

| Nível | Música | Eventos programados | Sensores | Tolerância para acerto | Tempo de queda |
|---|---|---|---|---|---|
| Fácil | Brilha Brilha Estrelinha | 42 notas simples | Azul, verde e vermelho | 250 ms antes a 400 ms depois | 1,6 s |
| Médio | Ode to Joy | 47 notas simples e 15 duplas; 62 eventos | Azul, verde e vermelho | 220 ms antes a 320 ms depois | 2,2 s |
| Difícil | Mozart — Eine kleine Nachtmusik | 58 notas simples e 24 duplas; 82 eventos | Azul, verde, vermelho e amarelo | 160 ms antes a 220 ms depois | 1,8 s |

O tempo de queda representa a antecedência visual da nota, não a velocidade de reprodução do arquivo. Os valores de tolerância definem quanto o toque pode se adiantar ou atrasar em relação ao instante previsto, tornando o julgamento mais exigente no nível Difícil. A quantidade de eventos da tabela não equivale, por si só, à confirmação de uma partida integral; a limitação identificada no encerramento de Mozart está descrita ao final deste README.

### Representação na matriz

No Fácil, as trilhas azul, verde e vermelha ocupam as colunas lógicas 0, 2 e 4. No Médio, essas cores ocupam as colunas 0, 1 e 2, enquanto a coluna 4 indica combinações; no Difícil, o amarelo ocupa a coluna 3 e a coluna 4 continua reservada às combinações. Em todos os níveis, a última linha da matriz é a região de acerto.

As notas duplas exigem a combinação exata de sensores, com acionamentos agrupados em até **90 ms** e um período de sobreposição entre os contatos. Manter um sensor pressionado não produz várias notas consecutivas, pois a entrada precisa ser liberada e permanecer solta por pelo menos **30 ms** antes de ser rearmada.

## Como jogar

1. Ligue o conjunto com o cartão microSD preparado e mantenha os sensores livres durante a inicialização.
2. No menu principal, selecione **Jogar**, escolha a dificuldade e confirme a música com A.
3. Aguarde a contagem regressiva e acompanhe as notas na matriz.
4. Toque os sensores correspondentes quando as notas alcançarem a última linha, respeitando as combinações indicadas.
5. Em caso de erro, solte todos os sensores e execute a nota destacada para liberar a retomada da música.
6. Para uma pausa voluntária, use o botão C externo ou o clique do joystick; A permite continuar. Use B para sair da rodada.
7. Ao concluir, consulte os acertos, o percentual, os pontos, as falhas e as notas corrigidas apresentados no OLED.

## Pontuação e resultados

A pontuação base depende do desvio temporal entre a ação e o instante previsto para a nota. Nas combinações, considera-se o maior desvio entre os sensores exigidos, e cada entrada precisa respeitar a tolerância do nível.

| Desvio temporal absoluto | Pontuação base |
|---|---:|
| Até 60 ms | 100 pontos |
| Acima de 60 ms e até 120 ms | 80 pontos |
| Demais acertos dentro da tolerância do nível | 60 pontos |

O combo representa a sequência de acertos consecutivos e determina um multiplicador de uma a quatro vezes. O acerto atual já participa da contagem: os acertos 1 a 9 usam multiplicador 1; de 10 a 19, multiplicador 2; de 20 a 29, multiplicador 3; e a partir de 30, multiplicador 4. Cada nota dupla conta como um único evento, sem multiplicar os pontos pela quantidade de sensores.

Uma falha interrompe o combo antes da correção, e a execução correta durante a pausa apenas libera a continuidade e incrementa o total de notas corrigidas. Ela não acrescenta pontos ou acertos e não remove a falha registrada, de modo que terminar a música após corrigir notas não equivale a obter 100% de acertos.

O percentual final corresponde à parte inteira de **100 × acertos ÷ total de eventos**. A tela final não apresenta erro temporal médio; os registros de desvio e de tentativas de correção são utilizados internamente.

## Hardware e ligações

O conjunto utiliza a BitDogLab com Pico W, quatro sensores capacitivos TTP223, DFPlayer Mini, cartão microSD, alto-falante e duas PCBs. As ligações abaixo correspondem à pinagem definida no firmware do projeto. **GP indica o número do GPIO, não a posição física do terminal no conector da placa.**

### Periféricos externos — ligações fio a fio

| Periférico | Terminal do periférico | Conectar na BitDogLab ou no módulo | Finalidade |
|---|---|---|---|
| Sensor azul | OUT ou SIG | **GP17** | Sinal de toque azul |
| Sensor azul | VCC | **3V3** | Alimentação de 3,3 V |
| Sensor azul | GND | **GND comum** | Referência elétrica |
| Sensor verde | OUT ou SIG | **GP16** | Sinal de toque verde |
| Sensor verde | VCC | **3V3** | Alimentação de 3,3 V |
| Sensor verde | GND | **GND comum** | Referência elétrica |
| Sensor vermelho | OUT ou SIG | **GP14** | Sinal de toque vermelho |
| Sensor vermelho | VCC | **3V3** | Alimentação de 3,3 V |
| Sensor vermelho | GND | **GND comum** | Referência elétrica |
| Sensor amarelo | OUT ou SIG | **GP15** | Sinal de toque amarelo, usado no Difícil |
| Sensor amarelo | VCC | **3V3** | Alimentação de 3,3 V |
| Sensor amarelo | GND | **GND comum** | Referência elétrica |
| DFPlayer Mini | RX | **GP0 — TX da Pico** | Receber os comandos enviados pela Pico |
| DFPlayer Mini | TX | **GP1 — RX da Pico** | Enviar respostas para a Pico |
| DFPlayer Mini | BUSY | **GP18** | Informar o estado de reprodução |
| DFPlayer Mini | VCC | **Alimentação de 5 V do conjunto** | Alimentação do módulo de áudio |
| DFPlayer Mini | GND | **GND comum** | Referência compartilhada com a Pico e os sensores |
| Alto-falante | Um terminal | **SPK1 do DFPlayer** | Saída de áudio |
| Alto-falante | Outro terminal | **SPK2 do DFPlayer** | Saída de áudio |
| Botão C externo, opcional | Um terminal do contato | **GP10** | Solicitar pausa manual |
| Botão C externo, opcional | Outro terminal do contato | **GND comum** | Fechar o contato ao pressionar |

Os sensores devem operar no modo momentâneo, com saída ativa em nível alto, e receber **3,3 V** para que seus sinais sejam compatíveis com a Pico. A comunicação do DFPlayer usa UART0 a **9600 bit/s, 8 bits de dados, sem paridade e 1 bit de parada**, com TX e RX cruzados: a saída TX de um dispositivo se conecta à entrada RX do outro.

A indicação **5 V** refere-se à alimentação, e não a um GPIO. Identifique o ponto de alimentação adequado na revisão da BitDogLab utilizada; se o DFPlayer receber energia de uma fonte separada, conecte o negativo dessa fonte ao GND comum, sem unir automaticamente sua saída positiva à alimentação USB. Os sinais que entram na Pico devem permanecer compatíveis com 3,3 V.

### Esquema dos sinais externos

O diagrama representa as conexões elétricas por nome de sinal; a posição dos blocos não corresponde à posição física dos conectores.

```mermaid
flowchart TD
    subgraph sensores[Placa dos sensores]
        AZ[Sensor azul]
        VE[Sensor verde]
        VM[Sensor vermelho]
        AM[Sensor amarelo]
    end
    P[BitDogLab com Pico W]
    D[DFPlayer Mini]
    F[Alto-falante]
    C[Botão C opcional]
    G[GND comum]

    AZ -->|OUT para GP17| P
    VE -->|OUT para GP16| P
    VM -->|OUT para GP14| P
    AM -->|OUT para GP15| P
    P -->|GP0 TX para RX| D
    D -->|TX para GP1 RX| P
    D -->|BUSY para GP18| P
    D ---|SPK1| F
    D ---|SPK2| F
    P ---|GP10| C
    C --- G
```

### Esquema de alimentação e terra

```mermaid
flowchart TD
    V3[3V3 da BitDogLab]
    V5[Alimentação de 5 V]
    S[VCC dos quatro sensores]
    D[VCC do DFPlayer]
    G[GND comum]
    P[GND da BitDogLab]
    SG[GND dos quatro sensores]
    DG[GND do DFPlayer]
    FG[Retorno da alimentação de 5 V]

    V3 --> S
    V5 --> D
    P --- G
    SG --- G
    DG --- G
    FG --- G
```

O terra precisa ter continuidade entre as duas PCBs e a BitDogLab, incluindo todas as regiões destinadas ao GND. Essa conferência é especialmente importante porque a montagem do projeto exigiu fios soldados para corrigir regiões isoladas. **O alto-falante é ligado entre SPK1 e SPK2; nenhum desses terminais deve ser conectado ao GND.**

### Recursos já conectados na BitDogLab

Os componentes abaixo são recursos da própria placa e normalmente não exigem jumpers externos. A tabela permite conferir a compatibilidade da revisão utilizada com a configuração do programa.

| Recurso | GPIOs utilizados | Função no jogo |
|---|---|---|
| OLED SSD1306 | **SDA GP2; SCL GP3** | Menus e indicadores; I²C1, endereço 0x3C |
| Matriz WS2812 5 × 5 | **GP7** | Trilhas, notas e linha de acerto |
| LED RGB | **Vermelho GP13; verde GP11; azul GP12** | Retorno visual de erro, acerto e pausa |
| Botão A | **GP5** | Confirmar, iniciar e retomar uma pausa manual |
| Botão B | **GP6** | Voltar ou sair da rodada |
| Clique do joystick | **GP22** | Alternativa ao botão C para pausa manual |
| Eixo Y do joystick | **GP26 — ADC0** | Navegação nos menus |
| Buzzer | **GP21** | Inicializado e silenciado; as músicas atuais usam o DFPlayer |

O eixo X do joystick não é utilizado para selecionar notas nesta versão, pois a execução ocorre pelos sensores capacitivos. O botão C em GP10 é uma entrada externa opcional; o clique do joystick permite a pausa sem acrescentar esse botão.

Antes de energizar o conjunto, confira as marcações de VCC, GND e sinal em cada módulo, a alimentação correta e a continuidade das conexões. A ordem física dos terminais deve ser identificada pela serigrafia do módulo, sem presumir que todos os sensores possuem a mesma disposição.

## PCBs e suporte 3D

### Placa dos sensores

A placa dos sensores distribui a alimentação e organiza os sinais dos quatro TTP223, mantendo suas áreas de toque acessíveis. Os conectores concentram as ligações à BitDogLab e facilitam a identificação das entradas, reduzindo a quantidade de conexões provisórias utilizadas durante o desenvolvimento.

![Placa montada com os quatro sensores de toque](pcb_sensores_pronta.jpeg)

### Terra isolado e correções com solda

Durante a montagem, foram identificadas regiões que deveriam compartilhar o GND, mas não apresentavam continuidade elétrica. A existência de cobre na placa não garantia, por si só, a interligação de todos os pontos, sendo necessário acrescentar fios soldados para unir as regiões e corrigir o circuito sem refazer toda a PCB.

As dificuldades de soldagem também exigiram atenção à fixação dos conectores e dos fios. Esse processo reforçou a necessidade de conferir as conexões reais da placa fabricada, além do desenho do circuito, para evitar que contatos inadequados comprometessem a alimentação e a interpretação dos sinais.

![Verso da PCB dos sensores com fios de interligação e pontos de solda](pcb_sensores_soldas.jpeg)

### Placa de áudio

A segunda PCB acomoda o DFPlayer e as conexões de alimentação, comunicação e alto-falante. A separação entre as placas permite organizar os módulos e verificar os circuitos de entrada e reprodução antes de integrar o jogo completo.

<p align="center">
  <img src="pcb_audio_pronta.jpeg" width="36%" alt="Placa de áudio com DFPlayer e alto-falante">
  <img src="pcb_audio_soldas.jpeg" width="36%" alt="Verso da placa de áudio com soldas">
</p>

### Modelagem e impressão 3D

O suporte foi modelado para acomodar a placa dos sensores, facilitar o manuseio e reduzir o contato direto com trilhas e soldas, preservando o acesso às superfícies de toque. O desenho recebeu uma estrutura traseira de apoio para melhorar a estabilidade e reservar espaço para os fios.

Uma das peças permanece como pendência de acabamento, e o conjunto ainda precisa da verificação definitiva do encaixe, da firmeza e do conforto durante a partida. O registro do modelo está disponível na [imagem do suporte no Tinkercad](modelo_suporte_3d.png); essa imagem não substitui um arquivo de impressão.

## Sincronismo e pausa

### Referência de tempo comum

A Pico acompanha o tempo transcorrido desde o início da música e utiliza essa mesma referência para calcular a posição das notas e avaliar os toques. A nota aparece na linha superior com a antecedência definida pelo nível e chega à última linha no instante programado, sem depender apenas da quantidade de atualizações da matriz.

Os sensores são registrados por interrupções, preservando o horário de cada mudança antes de seu processamento. Assim, o tempo gasto em outras tarefas não é confundido com um atraso do jogador, embora a resposta física dos componentes continue fazendo parte do comportamento do sistema.

### Compensação do DFPlayer

A média de **42,752 ms** medida entre o envio do comando de reprodução e a mudança do sinal BUSY orienta a antecipação do comando em relação ao fim da contagem regressiva. Com o acompanhamento de BUSY habilitado, a confirmação do módulo estabelece a referência efetiva de início, sem somar novamente a estimativa de atraso.

BUSY informa o estado do módulo, mas não fornece a posição exata dentro do MP3 nem mede diretamente o início acústico no alto-falante. Uma diferença residual pode exigir ajuste experimental, e as latências de pausa e retomada não devem ser consideradas iguais à de início sem medição específica.

### Pausa automática e retomada

Uma combinação incorreta, uma nota perdida ou uma tentativa sem nota elegível pode iniciar a correção. O jogo registra a falha, interrompe o combo e congela a indicação visual da nota pendente na última linha, enquanto solicita a pausa do áudio e aguarda sua confirmação.

Como a música pode avançar um pouco até o módulo processar a pausa, o sistema mantém separadas a imagem apresentada ao jogador e a posição musical preservada. Durante a correção, as demais notas não são marcadas como perdidas, e a ação solicitada deixa de exigir o instante original, mantendo as regras de combinação exata, liberação dos sensores e sobreposição nas notas duplas.

Após a correção, a reprodução é retomada e a referência de tempo é ajustada para excluir o período de espera. O relógio interno da Pico continua funcionando durante todo o processo, mas o tempo musical fica congelado enquanto a partida permanece pausada. A avaliação de pausas sucessivas e de notas muito próximas é necessária para verificar possíveis desvios na retomada.

### Atualização da interface

A matriz possui atualização nominal a cada **10 ms**, enquanto o OLED é redesenhado a cada **150 ms** e transmitido em partes. PIO e DMA auxiliam a transmissão dos dados para os LEDs, permitindo que o programa coordene outras tarefas; esses intervalos não substituem a referência musical e não representam uma medida de latência acústica.

## Organização dos códigos e arquivos de compilação

O repositório foi organizado para preservar as três etapas de desenvolvimento do BitHero. Os códigos correspondentes a cada fase estão separados nos arquivos **Projeto1**, **Projeto2** e **Projeto3**, permitindo acompanhar a evolução do sistema ao longo da disciplina.

- **Projeto1** reúne a primeira versão do BitHero, baseada nos recursos integrados da BitDogLab, com botões para execução das notas, buzzer para reprodução da melodia, matriz de LEDs, OLED e sistema inicial de pontuação.
- **Projeto2** corresponde à etapa de integração dos sensores capacitivos TTP223 e do DFPlayer Mini, além da inclusão dos níveis Fácil e Médio e da reprodução das músicas em MP3.
- **Projeto3** contém a versão final do sistema, com quatro sensores capacitivos, nível Difícil, música de Mozart e mecanismo de pausa automática para correção das notas.

Além dos códigos das três etapas, o repositório contém o arquivo **`CMakeLists.txt`**, responsável pela configuração da compilação com o Pico SDK. Esse arquivo define o executável do projeto, a placa utilizada e as bibliotecas de hardware necessárias para a aplicação, incluindo recursos de GPIO, ADC, I²C, PWM, PIO, DMA, UART, clocks e sincronização.

Dessa forma, os arquivos **Projeto1**, **Projeto2** e **Projeto3** registram a evolução do software, enquanto o **`CMakeLists.txt`** fornece a configuração necessária para compilar o código em C e gerar o firmware destinado à Raspberry Pi Pico W.
## Preparação e compilação

### Ambiente necessário

Utilize VS Code com o ambiente de desenvolvimento para Raspberry Pi Pico, Pico SDK, compilador ARM, CMake e uma ferramenta de compilação, como Ninja. O ambiente registrado pela dupla utiliza Pico SDK **2.3.1** e compilador ARM **15.2 Rel1**, com a configuração padrão direcionada à **Pico W**.

Abra a pasta raiz do projeto e permita a execução das ferramentas nessa pasta caso o VS Code esteja em modo restrito. A compilação depende das bibliotecas de ADC, I²C, PWM, PIO, DMA, clocks, UART e sincronização, já relacionadas no `CMakeLists.txt` do pacote preparado.

### Compilar

Em um terminal configurado com as ferramentas da Pico, execute:

```sh
cmake -S . -B build -G Ninja -DPICO_SDK_PATH="CAMINHO_DO_PICO_SDK" -DPICO_BOARD=pico_w
cmake --build build
```

Substitua `CAMINHO_DO_PICO_SDK` pela pasta real do SDK. No Windows, o caminho pode ser informado com barras `/`, mantendo as aspas; ao alterar o modelo da placa ou a versão do SDK, refaça a configuração em uma nova pasta de compilação para evitar configurações antigas incompatíveis.

Com o arquivo de configuração fornecido, o resultado esperado é `build/BitHero.uf2`. A compilação precisa terminar sem erros antes de tentar gravar o programa.

### Gravar e iniciar

1. Confira as conexões com a alimentação desligada.
2. Conecte a Pico ao computador mantendo BOOTSEL pressionado.
3. Copie `BitHero.uf2` para a unidade de inicialização apresentada pelo computador.
4. Aguarde a reinicialização e verifique a apresentação do menu no OLED.
5. Teste a navegação, os sensores e a reprodução antes de iniciar uma partida completa.

Esta versão utiliza **C/Pico SDK** e é gravada como firmware, não executada como um script MicroPython. A luz traseira acesa não confirma que o arquivo correto foi gravado nem que o programa chegou ao menu.

## Arquivos de áudio

Prepare o cartão microSD em um formato aceito pelo DFPlayer, como FAT32, e organize as faixas na pasta `MP3`:

| Caminho | Conteúdo esperado |
|---|---|
| `/MP3/0001.mp3` | Brilha Brilha Estrelinha |
| `/MP3/0002.mp3` | Ode to Joy |
| `/MP3/0003.mp3` | Mozart — Eine kleine Nachtmusik |

As tabelas atuais correspondem às versões a **60% da velocidade** descritas no código. O firmware não reduz automaticamente a velocidade do MP3, portanto devem ser usados os arquivos preparados para essas tabelas. Gravações com andamento diferente, silêncio inicial ou cortes exigem uma revisão dos tempos dos eventos e da duração da partida.

Os CSVs documentam as sequências programadas e não substituem as gravações. Para reproduzir o projeto, é necessário disponibilizar também os MP3s efetivamente usados nos testes; o pacote documental anteriormente preparado não contém esses arquivos.

## Testes e resultados obtidos

### Medições da etapa anterior

Foram registrados sete intervalos entre o comando de reprodução e a transição do sinal BUSY: **41,202; 44,003; 42,119; 44,543; 41,712; 42,444 e 43,239 ms**.

| Indicador | Resultado |
|---|---:|
| Número de medições | 7 |
| Média | 42,752 ms |
| Mínimo | 41,202 ms |
| Máximo | 44,543 ms |
| Amplitude | 3,341 ms |
| Desvio padrão amostral | 1,224 ms |

Nos testes de sensores, os registros de 30 ms entre a detecção da saída e o acionamento do LED correspondiam ao filtro configurado naquele programa de teste, não a uma medição isolada da latência física do TTP223. Também foram observados aproximadamente **80% a 90% de acertos** em partidas na etapa anterior, sem um protocolo comparativo que permita transferir essa faixa para todos os níveis da versão final.

### Integração final

As duas PCBs foram montadas e testadas, e o software incorporou os três níveis, as quatro entradas, a reprodução pelo DFPlayer e as pausas manual e automática. Os principais objetivos das etapas foram atendidos progressivamente, com adaptações na combinação de sensores do Difícil e pendências de acabamento mecânico e validação quantitativa da versão final.

### Testes no computador

O pacote inclui um teste da lógica que pode ser executado com GCC:

```sh
gcc -std=c11 tests/test_logica.c -o test_logica
./test_logica
```

No PowerShell, o executável pode ser iniciado com `./test_logica.exe`. O teste verifica acertos simples e duplos, erros, correção sem pontuação adicional e a correspondência da última linha com o instante alvo, além de identificar a inconsistência conhecida no término do Difícil. Essa verificação não testa os periféricos e não substitui a compilação para ARM ou os ensaios na placa.

## Dificuldades e diagnóstico

A transição de MicroPython para C exigiu preparar o ambiente de compilação e reorganizar as tarefas para melhorar o controle temporal. Em paralelo, a integração do DFPlayer acrescentou a latência de reprodução, e os sensores exigiram tratar acionamentos mantidos, liberações e diferenças naturais entre os instantes de toque dos dedos.

Na montagem física, o terra isolado e as dificuldades de soldagem demandaram interligações adicionais e conferência das conexões. Esses problemas evidenciaram que o funcionamento depende tanto do software quanto da continuidade elétrica e da estabilidade dos contatos.

| Situação | Verificação inicial |
|---|---|
| Tarefa de compilação indisponível | Conferir a abertura da pasta correta, a configuração do ambiente e o modo restrito do VS Code |
| Erro `hardware/adc.h: No such file or directory` | Conferir a inclusão da biblioteca `hardware_adc` na configuração de compilação e reconfigurar o projeto |
| Placa alimentada, mas sem menu | Conferir gravação do UF2, modelo selecionado e conexões do OLED |
| `BUSY PRESO EM ZERO` | Conferir o estado do módulo, a ligação de BUSY e o GND comum |
| `TIMEOUT INICIO DF` ou `DF/BUSY SEM RESPOSTA` | Conferir alimentação, UART, cartão, arquivos e sinal BUSY |
| `AUDIO PAROU ANTES` | Conferir duração da faixa, arquivo selecionado e término previsto da partida |
| `FILA DE TOQUE CHEIA` | Verificar excesso de transições nas entradas, conexões instáveis ou demora no processamento |
| Áudio e notas desalinhados | Conferir a versão exata do MP3, a tabela temporal e a compensação de início |
| Combinação dupla rejeitada | Verificar sensores exigidos, sobreposição, intervalo entre toques e liberação antes de nova tentativa |

As mensagens orientam a investigação, mas não determinam sozinhas a causa de uma falha; os diagnósticos pela USB e os testes isolados dos módulos ajudam a separar problemas de montagem, comunicação e lógica.

## Limitações e continuidade

Na implementação analisada, a tabela de Mozart possui eventos até **49,730 s**, enquanto o encerramento está configurado em **42,893061 s**, deixando nove eventos após o limite. O fluxo normal pode encerrar antes dessas notas, embora elas permaneçam no total usado para calcular o percentual. O ajuste exige conferir o MP3 utilizado e alinhar a duração da partida à sequência; essa divergência foi documentada sem modificar o código de referência.

Também permanecem como próximos passos:

- Concluir a peça de apoio pendente e avaliar encaixe, estabilidade, acesso aos sensores e proteção das conexões.
- Executar partidas completas em todos os níveis e verificar a última nota e o encerramento do áudio.
- Medir o alinhamento após pausas sucessivas, especialmente em sequências com notas próximas.
- Registrar resultados por nível com condições de teste consistentes.
- Reunir os arquivos finais de fabricação das PCBs, o modelo de impressão e os MP3s correspondentes às tabelas.

As fotografias e os layouts documentam a montagem, mas não substituem esquemáticos, arquivos KiCad, Gerbers ou modelos de impressão. As taxas de acerto e a latência de início apresentadas são resultados da etapa anterior; ainda não há uma série equivalente de medições para todas as condições da versão final.

## Referências

- [BitDogLab — repositório da plataforma](https://github.com/BitDogLab/BitDogLab).
- [Raspberry Pi — documentação do Pico SDK](https://www.raspberrypi.com/documentation/pico-sdk/).
- [DFRobot — documentação do DFPlayer Mini](https://wiki.dfrobot.com/dfr0299).
- [Keyboard Hero — projeto de referência de jogo musical com Raspberry Pi Pico](https://ece4760.github.io/Projects/Spring2025/jrv67_der242/keyboard--hero.html).

O desenvolvimento e os resultados também estão descritos nos relatórios das três etapas da disciplina EA801 e no notebook de implementação do BitHero.
