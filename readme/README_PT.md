<div align="center">

<img src="../assets/banner.png" alt="Home Screen Manager">

---

🇩🇪 [Deutsch](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_DE.md) · 🇬🇧 [English](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/README.md) · 🇪🇸 [Español](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_ES.md) ·  🇫🇷 [Français](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_FR.md) · 🇮🇹 [Italiano](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_IT.md) · 🇧🇷 **Português** · 🇹🇷 [Türkçe](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_TR.md)

---

**Ele faz simplesmente tudo na tela inicial do seu PS5.**<br>
Crie pastas; fontes, temas, música, avatares e ícones personalizados,<br>planos de fundo estáticos e animados; reorganize, renomeie e oculte qualquer ícone, e muito mais...

![Platform Playstation 5](https://img.shields.io/badge/Platform-PlayStation%205-003791?style=flat&amp;logo=playstation)
![Tested on FW 13.60](https://img.shields.io/badge/tested-FW%2013.60-2ea44f)
![Version 2.6](https://img.shields.io/badge/version-2.6-7a4bf2)
![License GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-555)

</div>

---

<div align="center">
<details>
<summary><b>📸 Clique para ver algumas capturas de tela 📸</b></summary>
<br>
<div align="left">
<b>Layout da pasta "Grade 2x2"</b>
<img src="../assets/screenshot004.png" alt="Layout da pasta Grade 2x2">
<br>
<b>Layout da pasta "Grade 3x3"</b>
<img src="../assets/screenshot005.png" alt="Layout da pasta Grade 3x3">
<br>
<b>Layout da pasta "Destaque"</b>
<img src="../assets/screenshot002.png" alt="Layout da pasta Destaque">
<br>
<b>Layout da pasta "Pilha"</b>
<img src="../assets/screenshot003.png" alt="Layout da pasta Pilha">
<br>
<b>Exibição Ícones em uma pasta aberta</b>
<img src="../assets/screenshot006.png" alt="Exibição Ícones em uma pasta aberta">
<br>
<b>Exibição Compacta em uma pasta aberta</b>
<img src="../assets/screenshot007.png" alt="Exibição Compacta em uma pasta aberta">
<br>
<b>Exibição Lista em uma pasta aberta</b>
<img src="../assets/screenshot008.png" alt="Exibição Lista em uma pasta aberta">
<br>
<b>Os ícones da PS Store, PS+ e Hub de Boas-vindas abrem o que você quiser</b>
<img src="../assets/screenshot001.png" alt="Os ícones da PS Store, PS+ e Hub de Boas-vindas abrem o que você quiser">
<br>
</details>
</div>
</div>

---

> [!IMPORTANT]
> Suas alterações na tela inicial continuam valendo mesmo quando o PS5 não está desbloqueado. O Home Screen Manager as grava no próprio banco de dados do console, então elas sobrevivem a reinicializações. Algumas funções, como abrir pastas, só funcionam se o Home Screen Manager estiver carregado depois do jailbreak, pelo autoload, por um payload manager ou pelo ícone na aba Mídia. Leia o [Guia de instalação](#installation-guide) para mais detalhes. Para a melhor experiência, acesse o menu do HSM de um PC ou celular na mesma rede do PS5 em `http://<PS5-IP>:9797`.

<a name="home-screen-manager-features"></a>
## Funções do Home Screen Manager

**NADA É APAGADO! UMA CÓPIA DE SEGURANÇA DE TUDO É FEITA! TODA ALTERAÇÃO PODE SER DESFEITA!**

   - **[Guia de instalação](#requirements)**
   - **[Crie suas próprias pastas](#folders)**
   - **Renomear qualquer ícone**
   - **Ocultar qualquer ícone**
   - **[Reorganizar ícones e pastas](#rearrange-tiles-and-folders)**
   - **Mover ícones entre as abas**
   - **Imagens personalizadas em qualquer ícone ou pasta**
   - **Iniciar qualquer jogo ou aplicativo pelo menu, no PC ou celular**
   - **[Ícones da PS Store, PS+ e Hub de Boas-vindas personalizados](#ps-store-ps-and-welcome-hub-tiles)**
   - **[Planos de fundo personalizados em qualquer ícone ou pasta](#wallpapers)**
   - **[Fundos animados](#animated-backgrounds)**
   - **[Foto de perfil personalizada (avatar)](#profile-pictures)**
   - **[Música da tela inicial personalizada](#home-screen-music)**
   - **[Fonte do sistema personalizada](#system-font)**
   - **[Limpar nomes de jogos](#clean-up-game-names)**
   - **[Autoload silencioso](#start-up-options)**
   - **[Exportar e importar todas as suas personalizações](#export--import)**
   - **[Aplicativo para PlayStation 5](#playstation-5-app)**
   - **Modo claro e modo escuro**
   - **Menu em 7 idiomas**


<a name="requirements"></a>
## Requisitos

- Um PS5 desbloqueado (testado no firmware **13.60**)
- [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) e/ou [ShadowMount+](https://github.com/drakmor/ShadowMountPlus)
- `HomeScreenManager.elf` e/ou **PPSA979797.zip** da página de [Releases](https://github.com/lazyboy6791/PS5HomeScreenManager/releases), da [Prospero Store](https://prosperostore.net/app/PPSA97979/), da [Brewology](https://store.brewology.com/ps5/home-screen-manager/) ou da [Recomp Store](https://recompstore.com/game/SUB8268)


<a name="installation-guide"></a>
## Guia de instalação

Há 2 formas de instalar o Home Screen Manager. Para o melhor resultado use as duas, mas você também terá que atualizá-las separadamente.

**Método 1:** inicie o [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) no PlayStation 5 e adicione o `HomeScreenManager.elf` mais recente da página de [Releases](https://github.com/lazyboy6791/PS5HomeScreenManager/releases) de uma destas formas:
   - **No Payload Manager:** vá em **Settings > Multiple Payload Sources > Manage Sources**, adicione [este URL](https://raw.githubusercontent.com/lazyboy6791/PS5HomeScreenManager/main/payloads.json) e baixe-o de lá. Com este método, as atualizações também são encontradas.
   - **Celular ou PC:** na mesma rede do PS5, abra `http://<PS5-IP>:8084`, vá em **Get Payloads > Upload ELF Payload** e escolha o arquivo no seu dispositivo.
   - **USB:** copie o arquivo para a raiz de uma unidade exFAT ou FAT32, no Payload Manager vá em **Settings > Scan USB Payloads** e depois em **Get Payloads > USB Storage > Copy to Internal**.
   - **FTP ou gerenciador de arquivos:** copie o arquivo do seu dispositivo para `/data/pldmgr/payloads/`.
   - Inicie o **HomeScreenManager** pelo Payload Manager.
   - O menu abre no navegador do PS5 e também pode ser acessado de um PC ou celular na mesma rede do PS5 em `http://<PS5-IP>:9797`.
>  [!Note]
> Adicione o HSM ao autoloader do Payload Manager para que suas funções estejam sempre disponíveis.
> - No Payload Manager, vá em **Autoload > Add Item to Sequence** e escolha **HomeScreenManager**.
> - No Home Screen Manager, abra as **Opções de inicialização** e escolha **Silencioso ao iniciar pelo Autoload**.
> - A partir daí, o HSM inicia em silêncio, em segundo plano. O menu continua acessível de um PC ou celular na mesma rede do PS5 em `http://<PS5-IP>:9797`, e o menu no navegador do PS5 também continua acessível iniciando o HSM de novo pelo Payload Manager ou pelo **ícone na aba Mídia**, como descrito no **Método 2**.

**Método 2:** instalar um ícone na aba Mídia do PS5
   - Baixe o **PPSA97979.zip** mais recente da página de [Releases](https://github.com/lazyboy6791/PS5HomeScreenManager/releases), da [Prospero Store](https://prosperostore.net/app/PPSA97979/), da [Brewology](https://store.brewology.com/ps5/home-screen-manager/) ou da [Recomp Store](https://recompstore.com/game/SUB8268)
   - Copie a **pasta PPSA97979** descompactada para `/data/homebrew/` no seu PS5 por **FTP ou gerenciador de arquivos**.
   - Quando terminar, o [ShadowMount+](https://github.com/drakmor/ShadowMountPlus) vai detectá-la e **instalar um ícone na aba Mídia**
   - Clique no ícone e o Home Screen Manager será carregado
   - O menu abre no navegador do PS5 e também pode ser acessado de um PC ou celular na mesma rede do PS5 em `http://<PS5-IP>:9797`.
>  [!IMPORTANT]
> Usando só o método 2, você sempre terá que iniciar o HSM manualmente depois do jailbreak para usar suas funções.

<a name="getting-started"></a>
## Primeiros passos

| Para... | Faça isto |
|---|---|
| Ocultar um ícone | Encontre-o com a busca ou os filtros de aba e toque em **Ocultar**. **Mostrar** o traz de volta. |
| Criar uma pasta | Toque em **Criar nova pasta**, dê um nome, escolha a aba e a cor, toque nos jogos e toque em **Salvar pasta**. |
| Renomear um ícone, ou trocar a imagem ou o plano de fundo dele | Toque em **Editar** ao lado. |
| Iniciar um jogo ou aplicativo | Toque em **Abrir**. Funciona também com os ocultos. |
| Ver suas alterações | O que foi ocultado e as pastas aparecem depois que você abre e fecha qualquer jogo, ou reinicia. Nomes, imagens e planos de fundo aparecem depois de **Atualizar a tela inicial agora**. |

<a name="the-menu"></a>
## O menu

1. **Pastas e ícones**
2. **Opções de pastas e ícones**
3. **Ícones da PS Store, PS+ e Hub de Boas-vindas**
4. **Planos de fundo**
5. **Fundos animados**
6. **Fotos de perfil**
7. **Música da tela inicial**
8. **Fonte do sistema**
9. **Limpar nomes de jogos**
10. **Opções de inicialização**
11. **Configurações de atualização**
12. **Exportar e importar**
13. **Configurações avançadas**

A lista **Idioma** no topo, embaixo do botão Modo claro, mostra o menu, as páginas das pastas e as notificações no console em inglês, alemão, francês, espanhol, português, italiano ou turco. **Igual ao console** (o padrão) segue o idioma em que o PS5 está configurado; um idioma sem lista aparece em inglês. O registro continua em inglês.

<a name="folders"></a>
## Pastas

Uma pasta é um ícone na aba **Jogos** ou **Mídia**. Ao selecioná-la, abre uma página parecida com a Biblioteca de jogos: escolha um jogo e ele inicia.

- Os jogos de uma pasta ficam ocultos na tela inicial. Um jogo pode estar em mais de uma pasta e continua oculto enquanto estiver em alguma delas. Tire-o da última pasta e ele volta, a não ser que você o tenha ocultado antes.
- Dê uma cor à pasta (**Estilo PS5** é uma mistura fixa das cores do anel de destaque do PS5), ou escolha o quadriculado para **sem cor** (transparente).
- Use os jogos como imagem da pasta (cinco estilos: Grade 2×2, Grade 3×3, Pilha, Destaque, Único), ou escolha sua própria imagem e plano de fundo. Toda imagem que você escolhe abre primeiro uma janela de recorte e zoom.
- **Mostrar jogos aleatórios na capa da pasta**, **Cor aleatória** e **Layout aleatório** (no editor de pastas, para a imagem automática; cada uma pode ser marcada sozinha) mudam a capa de vez em quando: outros jogos da pasta, outra das doze cores lisas, outro layout (Grade 2×2, Grade 3×3, Pilha ou Destaque; não Único). Elas mudam quando a pasta é aberta e quando um jogo começa, no máximo com a frequência que **Trocar a cada** permite (**Padrão**: toda vez, ou de 5 a 120 minutos). Cada jogo e cada cor aparece antes que algum se repita, e a cor e o layout que você escolheu ficam salvos para quando você desmarcar. A nova capa aparece quando a tela inicial é redesenhada, por exemplo ao voltar de um jogo. Com sua própria imagem, as três ficam desmarcadas e acinzentadas. Um jogo que não está mais instalado sai da capa sozinho (quando o Home Screen Manager inicia e quando a pasta é aberta), aleatório ou não.
- Aplicativos web como o Payload Manager também podem ficar em pastas. Selecionar um abre a página dele.
- Se outro jogo estiver em execução, a página da pasta pergunta antes de fechá-lo.
- O direcional funciona na página da pasta. O primeiro jogo fica destacado quando a pasta abre, o direcional move o destaque e o X inicia o jogo destacado. Mover o ponteiro devolve o controle a ele.
- A página da pasta mostra no topo a imagem e o nome da pasta, uma linha com a quantidade, o botão **Ordenar por** e o menu **Exibição** (**Ícones** com as imagens, **Compacta** com imagem e título em uma linha, ou **Lista** só com os títulos) e ao lado um menu para **Ícones por linha** (Ícones, de 5 a 10, padrão 6) ou **Colunas** (Compacta e Lista, de 1 a 3, padrão 1); suas escolhas são lembradas. Embaixo dos jogos fica o link **Editar esta pasta no Home Screen Manager**. Cada um pode ser desligado nas **Opções de pasta**. **Cor de destaque**, na linha do **Ordenar por** da página da pasta, define a cor do destaque em volta do jogo selecionado: **Estilo PS5** (o padrão, o anel em movimento que a própria Biblioteca de jogos do PS5 usa), branco, dourado, azul PlayStation ou uma das cores de pasta.
- **Ordenar por** é um menu suspenso: Nome, Usados recentemente ou Data de instalação, cada um ↑ ou ↓, ou **Personalizado**, a ordem definida no editor de pastas (o editor mostra primeiro os jogos da pasta, com ▲▼ para movê-los). Ordenar por, Visualização, Ícones por linha / Colunas e Cor de destaque ficam guardados para cada pasta separadamente, no console, então são os mesmos no PS5 e no celular, e os backups os mantêm. **Padrão**, a primeira opção de cada menu, volta às configurações padrão de pasta. Mover jogos com ▲▼ no editor coloca a pasta em **Personalizado** ao salvar. **Usar também esta cor como cor de fundo dentro desta pasta** (abaixo da cor no editor de pastas, não para Estilo PS5 nem sem cor) dá à pasta aberta um fundo na cor da pasta, no modo escuro e claro.
- Uma pasta fica na aba em que foi criada. A aba é escolhida ao criar a pasta; a página de edição não tem escolha de aba. Para ter uma pasta na outra aba, crie uma nova lá.
- Adicionar um ícone passa pelo instalador do console, o que normalmente leva cerca de 10 segundos, mas pode levar até cerca de 100 segundos em firmwares mais novos. O editor de pastas avisa isso acima dos botões, o menu mostra **Criando pasta…** e espera, e o Home Screen Manager continua respondendo enquanto isso. Durante a instalação, o console traz de volta os jogos ocultos em pastas; o Home Screen Manager oculta cada um de novo na hora. A pasta nova ou alterada aparece sem reiniciar a tela inicial. Salvar uma pasta sem alterar nada não faz nada e diz **Nada foi alterado**.
- Editar uma pasta que já existe (nome, cor, jogos, imagem) é gravado direto no banco de dados da tela inicial sempre que possível, o que leva segundos. Criar uma pasta, trocar o plano de fundo dela, ou uma pasta cujo ícone não pode ser atualizado assim, passam pelo instalador.

<a name="wallpapers"></a>
## Planos de fundo

Abra **Planos de fundo** para dar o mesmo plano de fundo a muitos jogos de uma vez. Ele mostra antes o que vai fazer, faz uma cópia do banco de dados da tela inicial (`app.db.before-bulk`) antes de gravar qualquer coisa, e reinicia a tela inicial sozinho no fim, com uma mensagem e um contador enquanto trabalha.

Escolha uma imagem (de um USB, do seu celular ou PC, ou da pasta de imagens). O Home Screen Manager a recorta em 16:9 a partir do centro, mostra o resultado com avisos se ela for pequena ou não for 16:9, e lista cada jogo com uma caixa de seleção e os botões **Selecionar tudo** / **Desmarcar tudo**. A lista aparece assim que você abre a seção, e nada vem marcado. Aplicativos, pastas e ícones do sistema que aceitam plano de fundo também aparecem. Jogos sem entrada de plano de fundo no banco de dados não podem ter um e são ignorados, e as pastas não entram. **Substituir os planos de fundo que já defini** vem desligado, para que seu próprio trabalho nunca seja desfeito por engano.

A imagem é convertida uma vez para cada formato de arquivo e o resultado é compartilhado entre os jogos (vinculado quando a unidade permite, copiado quando não), então uma biblioteca grande leva segundos ou minutos, não horas. O registro diz quantos arquivos foram vinculados e quantos foram copiados. Se o armazenamento do console ficar quase cheio, a tarefa para sozinha e o que já foi feito fica. **Usar o original em todos** recoloca todos os planos de fundo originais, com a mesma mensagem e o mesmo contador.

**Jogos sem entrada de plano de fundo.** Eles ficam na lista normal como os outros e também recebem sua imagem quando você os marca: o HSM preenche os espaços vazios deles no banco de dados da tela inicial, no formato que os outros ícones usam no mesmo lugar (o registro informa o que encontrou e escolheu). Eles levam a nota "jogo sem plano de fundo próprio", porque **Usar o original** não devolve plano de fundo nenhum a eles. Os ícones do sistema (Biblioteca de jogos, Galeria de mídia etc.) não entram: a tela inicial não guarda um plano de fundo que é dado a eles.

**Pastas.** Suas pastas aparecem como um grupo próprio, desmarcadas no início (**Selecionar tudo** as inclui). Uma imagem vai em cada pasta marcada, e todas as pastas são registradas no console de uma vez, então é rápido. **Substituir** e **Usar o original** também funcionam para pastas.

**Ícones do sistema.** PlayStation Plus, PlayStation Store, TV e vídeo, Música, Todos os aplicativos, Hub de Boas-vindas, Biblioteca de jogos, Galeria de mídia, Biblioteca de aplicativos, Share Play, Reprodutor de disco, Disco não suportado e Reprodução Remota (13 ícones) também podem ter plano de fundo, um por um (**Editar** ao lado do ícone) ou junto com o resto. O console guarda esses planos de fundo como arquivos em `/system_ex/vsh_asset`, então o HSM grava a imagem lá no mesmo tipo de arquivo. Na primeira vez que um ícone é alterado, o arquivo original é copiado para `/data/homescreenmanager/sysbg`, e **Usar o original** recoloca essa cópia byte a byte (**Usar o original em todos** também cobre esses). A tela inicial mostra o novo plano de fundo depois de reiniciar, e uma alteração nesses arquivos pode exigir reiniciar o console em alguns firmwares.

**Plano de fundo padrão.** Embaixo de **Substituir os planos de fundo que já defini** há mais uma opção, **Alterar o plano de fundo padrão do PS5**. É o arquivo de plano de fundo principal do console (`bg_hub_default.dds.zst`, junto aos dos ícones do sistema), a imagem que todo jogo e aplicativo sem plano de fundo próprio mostra, inclusive aqueles cujas entradas o HSM não consegue preencher. Marque-a e toque em Aplicar para usar sua imagem ali. Funciona como um ícone do sistema: o original é guardado, **Usar o original nos selecionados** (com a opção marcada) ou **Usar o original em todos** o recoloca byte a byte, e a tela inicial pode precisar reiniciar para mostrá-lo. Só aparece se o console tiver esse arquivo.

**Imagens dos ícones do sistema.** A imagem da PlayStation Store, PlayStation Plus, Biblioteca de jogos, Biblioteca de aplicativos, Galeria de mídia, Hub de Boas-vindas, TV e vídeo, Música e Todos os aplicativos pode ser trocada no editor como a de um jogo (**Editar** ao lado do ícone, só ali, não na alteração em lote). Essas imagens são arquivos do console (`icon0.png` dentro da pasta do próprio ícone em `/system_ex/rnps/apps`, ou em `/mnt/rnps/apps` em firmwares que mantêm uma cópia ativa, que é usada primeiro). Na primeira vez que um ícone é alterado, o arquivo dele é copiado para `/data/homescreenmanager/sysicon`, e **Usar o original nos selecionados** (com a opção marcada) ou **Usar o original em todos** o recoloca byte a byte (**Usar o original em todos** também cobre esses). A tela inicial mostra a nova imagem depois de reiniciar.

<a name="animated-backgrounds"></a>
## Fundos animados

**Fundos animados** toca um vídeo como fundo da tela inicial. É o [LiveShell](https://github.com/ZiZc3/LiveShell) de ZiZc3, integrado ao Home Screen Manager (só as partes de que precisa, com algumas mudanças, veja `third_party/animated_backgrounds`), então não é preciso um payload separado.

- **Vídeos.** Adicione até 20 vídeos MP4 de até 300 MB cada a partir de um pendrive do PS5 ou do seu celular ou PC. Cada vídeo é verificado ao ser adicionado: até 1080p (1920x1080), H.264 até o nível 4.2 ou HEVC até o nível 4.1, 8 bits 4:2:0, não fragmentado e não cortado. Todo o resto é recusado com o motivo. Depois de um envio, pelo menos 2 GB precisam continuar livres no console. Os vídeos ficam em `/data/homescreenmanager/animated_backgrounds/video`. Uma pasta `/data/LiveShell` do LiveShell real nunca é tocada.
- **Início.** Marque **Mostrar o fundo animado** para pelo menos um usuário e pressione **Aplicar e ativar o fundo**. Quando o Home Screen Manager inicia, o fundo animado entra na tela inicial depois do **Atraso na inicialização** (Nenhum, 1 a 10 segundos em segundos inteiros, ou 15 segundos a 5 minutos; 1 minuto por padrão). Ele é entregue ao carregador de ELF na porta 9021, como um payload.
- **Usuários.** Cada usuário tem um quadro. Desmarque **Mostrar o fundo animado** e esse usuário vê o fundo normal. Com o vídeo aleatório desligado, cada usuário pode ter seu próprio vídeo, que toca quando ele entra.
- **Vídeo aleatório** escolhe um vídeo aleatório quando o Home Screen Manager inicia e toda vez que a tela inicial reinicia (também depois do modo de descanso). Cada usuário recebe então o vídeo aleatório.
- **Quando um vídeo terminar:** tocar de novo, o próximo vídeo em ordem ou o próximo vídeo aleatório (cada vídeo uma vez antes que algum se repita).
- **Ocultar em Configurações** (ligado por padrão) mostra lá o fundo normal. **Ocultar enquanto um jogo estiver aberto em segundo plano** deixa o vídeo desligado enquanto um jogo está suspenso. Enquanto você joga, o vídeo sempre para.
- **Som do vídeo** (0 a 100, 0 por padrão): em 0 a música da sua tela inicial toca. Acima de 0, um vídeo com som toca o próprio som e a música da tela inicial para enquanto ele toca.
- **Escurecer** (0 a 80 %, 25 % por padrão) deixa o vídeo mais escuro. **Vinheta** (0 a 100 %, desligada por padrão) escurece as bordas.
- **Tipo de fundo:** **Vídeo** ou **Zoom nos fundos dos jogos**. Com o zoom nenhum vídeo é reproduzido: quando você destaca um ícone na tela inicial, a imagem de fundo dele (também uma colocada pelo Home Screen Manager) se aproxima e se afasta devagar, sem parar. Um ícone sem imagem de fundo não faz zoom. **Profundidade do zoom** (5 a 30 %, 10 % por padrão) e **Velocidade do zoom** (de 1, a mais lenta, a 10, a mais rápida, 8 por padrão) ficam nas propriedades do fundo e mudam na hora enquanto o zoom roda. Os usuários, o atraso de início, as duas opções de ocultar, escurecer e vinheta também valem para o zoom.
- **Efeito Ken Burns** é um terceiro tipo de fundo: o mesmo zoom, e a imagem também se move em uma direção aleatória para cada ícone destacado, nunca tanto que a borda apareça. **Distância do movimento** (50 a 100 %, 50 % por padrão) define o quanto ela se desloca; **Velocidade do movimento** define a velocidade do movimento e do zoom (é a velocidade do zoom); a profundidade do zoom é a mesma do zoom.
- **Seu próprio plano de fundo para o zoom e o Ken Burns:** com **Usar este efeito nos planos de fundo dos seus jogos e apps** o efeito roda na imagem do ícone destacado; com **Usar este efeito nos seus próprios planos de fundo enviados** ele roda em uma imagem sua, seja qual for o ícone destacado, e começa na hora (sem precisar trocar de ícone). Adicione até 20 planos de fundo com **Escolher do USB do PS5** ou **Procurar neste dispositivo** (recortados em 16:9 como nos planos de fundo em lote, salvos em tamanho real); cada usuário pode ter o seu, ou marque **Usar um plano de fundo aleatório a cada**: a cada início do Home Screen Manager e a cada Aplicar, ou, com um tempo escolhido (5 a 120 minutos), também no próximo início ou fechamento de jogo ou abertura de pasta depois que esse tempo passar. **Usar o original** volta o efeito para os planos de fundo dos seus jogos e apps; seus planos de fundo continuam na lista (cada um é removido com o seu ×).
- **Um efeito aleatório a cada:** escolhe um dos efeitos (Ken Burns, vídeo, zoom) a cada início do Home Screen Manager e a cada Aplicar, cada um uma vez antes de uma nova rodada e nunca o mesmo duas vezes seguidas. Com um tempo escolhido (5 a 120 minutos), o próximo início de jogo, fechamento de jogo ou abertura de pasta depois desse tempo traz outro efeito. Com o plano de fundo aleatório ativado, um efeito novo também traz um plano de fundo novo, e o tempo dele começa de novo.
- **Propriedades do fundo** (som do vídeo, escurecer e vinheta) mudam na hora enquanto o vídeo está sendo reproduzido e são salvas sozinhas, sem nenhum botão. Enquanto nenhum vídeo está sendo reproduzido, elas não podem ser movidas.
- **Aplicar e ativar o fundo** liga o fundo animado, ou passa as configurações alteradas para o que está em execução sem reiniciar a tela inicial. **Desligar o fundo** para o fundo e reinicia a tela inicial uma vez. Todas as configurações ficam, então **Aplicar e ativar o fundo** o liga de novo como estava.
- **Segurança.** Ele roda dentro da tela inicial, o que o torna a parte mais arriscada do Home Screen Manager. Se a tela inicial travar duas vezes logo depois que ele entrar, ele para de vez e você recebe uma notificação. Se o LiveShell real já estiver em execução, o Home Screen Manager não inicia o seu e o menu diz isso. O log detalhado dele é `/data/homescreenmanager/animated_backgrounds/liveshell.log`. O log do Home Screen Manager recebe só algumas linhas.

<a name="ps-store-ps-and-welcome-hub-tiles"></a>
## Ícones da PS Store, PS+ e Hub de Boas-vindas

Na seção **Ícones da PS Store, PS+ e Hub de Boas-vindas**, os ícones da PlayStation Store, do PlayStation Plus e do Hub de Boas-vindas podem abrir outra coisa: um link da lista, um que você digita (uma página web ou um link do console), ou **Abrir qualquer aplicativo ou jogo instalado no console**, que lista o que está instalado para o ícone abrir o que você escolher. Um aplicativo que só abre uma página web (PS4Mount ou ShadowMount+, por exemplo) é aberto no próprio endereço. O ícone recebe o nome do que ele abre, e o menu mostra **Abre como …** com esse nome. Toque em **Aplicar**; a tela inicial é atualizada sozinha. Em Pastas e ícones, esses três ícones só permitem mudar a imagem e o plano de fundo: o nome vem desta seção e eles não podem ser movidos para outra aba. Um ícone redirecionado aparece com o próprio nome e o que ele abre, por exemplo "PlayStation Plus (abre Trophies)".

- **Usar também a imagem dele** (ao lado da lista de aplicativos e jogos) coloca também a imagem desse aplicativo ou jogo no ícone. A imagem é gravada no próprio arquivo de imagem do ícone, do jeito que você trocaria à mão, então o console não consegue recolocar a própria imagem durante uma instalação. A imagem do próprio ícone é guardada e volta quando o ícone abre outra coisa ou recebe de volta o próprio link.
- **Limpar o plano de fundo da PlayStation Store**, **Limpar o plano de fundo do PlayStation Plus** e **Limpar o plano de fundo do Hub de Boas-vindas**: cada ícone tem a sua própria caixa, que remove a mensagem de entrada e o botão de entrar da tela atrás desse ícone. Só funciona junto com um link: escolha um link, marque a caixa e toque em **Aplicar**. Desmarque e toque em **Aplicar** para desligar.
- **Mostrar este ícone na tela inicial** (PlayStation Plus e Boas-vindas): um console que nunca entrou na PlayStation Network mantém esses dois ícones escondidos. O ícone só é mostrado junto com um link (Boas-vindas: ou com os widgets, veja abaixo): escolher um link marca a caixa sozinho, e voltar para nenhum link desmarca. **Aplicar** mostra então o ícone com o seu link para cada usuário para quem o console o tem. Um ícone nunca é adicionado. Quando cada usuário já tem o ícone do próprio console, não há caixa e o ícone funciona como o da Store. Para tirar um ícone mostrado, toque em **Usar o original**, que recoloca tudo. Um ícone mostrado fica em Pastas e ícones, no editor e em Planos de fundo como os outros, sem botão **Ocultar**. Quando o console não tem link de abertura para o ícone, a seção só diz **Este ícone não pode ser mostrado no seu console** (com **Usar o original** se o Home Screen Manager o mostrou antes).
- **Boas-vindas** pode ser usado de uma de duas maneiras, não as duas: o quadro **Redirecionar o ícone** (um link e a limpeza, como acima) ou o quadro **Widgets do Hub de Boas-vindas (FW 10.00 ou superior)** com **Mostrar os widgets do Hub de Boas-vindas**, que mostra o ícone com o conteúdo do próprio Hub de Boas-vindas. Escolher um link deixa o quadro dos widgets acinzentado, e marcar os widgets deixa o quadro de redirecionamento acinzentado. Os widgets precisam de um usuário ativado e conectado (login real ou falso, veja Ativação da conta offline); até lá o quadro fica acinzentado. Um só **Aplicar** e um só **Usar o original** valem para os dois quadros. Enquanto os widgets estão ligados, os valores que o [Welcome Hub Activator](https://github.com/ghost1372/WelcomeHubActivator) grava também são gravados, e os valores próprios do ícone voltam quando estão desligados. Se o console mudar algo disso, o Home Screen Manager grava de novo e o log diz isso.

Na primeira vez que um ícone é alterado, o que ele tinha é guardado, e **Usar o original** (ou Desfazer tudo) recoloca o link, o nome, a imagem e a limpeza, mesmo que o ícone não tivesse link nenhum. Se o console gravou o próprio link de volta enquanto o Home Screen Manager não estava rodando, o Home Screen Manager recoloca o seu na próxima inicialização. Isso altera o próprio banco de dados do console: se um ícone deixar de abrir, use o original. A ideia vem do [JailbreakStore]by maj0r (licença MIT).

<a name="offline-account-activation"></a>
## Ativação da conta offline

Nas **Configurações avançadas**, **Ativação da conta offline** tem um quadro por usuário, com a foto de perfil do usuário (ou a primeira letra do nome) e o nome:

- **Ativar a conta**: marcada, mostra **ID da conta:** com o ID que será gravado: o próprio do usuário se ele tiver um, senão um feito a partir do nome do usuário, como o [ProsperoMgr](https://github.com/notmaj0r/ProsperoMgr) faz. Ele pode ser alterado (16 caracteres, 0-9 e a-f). **Ativar** grava três valores no registro do console (o número da conta, o tipo e os sinalizadores). Alguns jogos e apps passam a tratar o usuário como um perfil ativado. Quando ativa, o quadro mostra **Conta ativa** com uma marca amarela, o ID fica acinzentado e o botão vira **Desativar**, que recoloca os valores próprios do usuário. Um usuário que o próprio console ativou aparece como ativo e é deixado como está.
- **Login falso** faz o que o login falso do ProsperoMgr faz, mas só nos valores próprios desse usuário: os valores de login no registro e os dois arquivos `config.dat` e `np/auth.dat` na pasta do usuário. Ele precisa da conta ativada, e o console precisa ser reiniciado depois. Com o login feito, o quadro mostra **Conectado** e o botão vira **Desfazer o login falso**, que recoloca tudo. Enquanto o usuário está com login falso, **Desativar** fica acinzentado. Funciona com qualquer conta ativa, também com uma ativada fora do Home Screen Manager.
- Uma janela diz o que foi feito, e **Desfazer tudo o que alterei** também desfaz cada ativação e login falso.

Ativar uma conta de usuário muda o ID da conta, e os jogos salvos, principalmente os de PS4, podem ficar inutilizáveis com o novo ID. Desativar recoloca o ID original, ou uma ferramenta de saves pode regravar os jogos salvos com o novo ID.

<a name="home-screen-music"></a>
## Música da tela inicial

Toca a sua própria música na tela inicial. Na seção **Música da tela inicial**, escolha uma música WAV ou MP3 de um USB ou envie uma do dispositivo que você está usando (até 100 MB). O próprio Home Screen Manager a converte para o formato de música do console (ATRAC9), então você não precisa criar um arquivo `.at9`:

- o volume é igualado automaticamente ao da música do console, e um controle de **volume** (de cerca de -12 dB a +12 dB, padrão 0) o ajusta a partir daí. Alterar o volume exige converter a música de novo;
- músicas com mais de 5 minutos são cortadas em 5 minutos, e depois a música se repete (o limite é um número, `MUSIC_MAX_SECONDS`, em `src/audioin.h`);
- músicas mono e estéreo são usadas como estão; uma música com mais canais é mixada em estéreo (os outros alto-falantes ficam em silêncio);
- as pontas são suavizadas rapidamente para a repetição não estalar, um player de **Prévia** toca a música escolhida no menu (se o navegador conseguir tocá-la), e o menu mostra o nome, a duração, se foi cortada e o nível escolhido, com uma barra de progresso e um botão **Cancelar**;
- o resultado é decodificado de novo e comparado com a música antes de substituir qualquer coisa; se a verificação falhar, se o console entrar em repouso durante a tarefa ou se ela for cancelada, o arquivo do console fica como estava.

Só `/system_ex/vsh_asset/bgm_home.at9` é alterado, nenhuma outra música ou som. Na primeira vez, o arquivo do console é copiado para `/data/homescreenmanager/music`, e **Usar a música original** (e **Desfazer tudo o que alterei**) o recoloca byte a byte. Se o arquivo foi alterado por outra coisa nesse meio-tempo (uma atualização de firmware, outra ferramenta), ele é deixado como está e o menu avisa. Se outra ferramenta, como o Prospero Themes, já tiver trocado a música, a "original" que o HSM guarda é o arquivo dessa ferramenta; o HSM não consegue saber. A nova música pode só tocar depois que a tela inicial ou o console reiniciar. Um jogo ou aplicativo com música própria toca essa música quando você o destaca; a música da tela inicial só toca em ícones sem música própria (é o comportamento do console e não tem configuração). Testado no firmware 13.60; outras versões podem ser diferentes.

<a name="system-font"></a>
## Fonte do sistema

Troque a fonte com que o console inteiro escreve os textos, na seção *Fonte do sistema* do menu.

- **Fontes incluídas.** Dez fontes estão incluídas: Copperplate Gothic Bold, Black Ops One, Batman Forever Alternate, Mortal Kombat 4, Angry Birds, Shojumaru, Firecat, Distant Galaxy, God of War e Homoarakhn. Elas estão em ordem de A a Z, e cada uma aparece com o próprio tipo de letra.
- **Fontes do console.** Sony System Font Italic e Sony System Font Typewriter aparecem na mesma lista quando todos os arquivos delas estão no console.
- **Sua própria fonte.** Adicione um arquivo `.ttf` ou `.otf` escolhendo-o de um USB do PS5 ou enviando-o deste dispositivo (o envio fica oculto no navegador do PS5). *Baixar uma coleção de fontes* busca [font_collection.zip](https://raw.githubusercontent.com/lazyboy6791/PS5HomeScreenManager/main/assets/font_collection.zip) no repositório do HSM no GitHub. Suas próprias fontes ficam na lista até você removê-las.
- **Usar uma fonte.** Escolha uma fonte e toque em *Usar esta fonte*. A fonte em uso fica destacada em dourado com "Em uso no momento". A tela inicial é atualizada sozinha depois, ou espera se "Fazer várias alterações antes de atualizar a tela inicial manualmente" estiver ligado.
- **Voltar atrás.** *Usar a fonte original* recoloca as fontes do próprio console. *Desfazer tudo o que alterei* também faz isso.
- **Segurança.**
  - Antes da primeira alteração, o HSM copia as quatro fontes do próprio console (SST-Light, -Roman, -Medium, -Bold) e nunca sobrescreve essas cópias.
  - Os quatro arquivos novos são gravados por completo com nomes temporários e só são renomeados para o lugar certo quando todos estão completos, então uma gravação que falha não muda nada.
  - A unidade das fontes só fica gravável nesse momento.
  - Depois de uma alteração, o HSM observa a tela inicial por 30 segundos. Se ela reiniciar sem parar ou não voltar, as fontes originais são recolocadas automaticamente e o menu diz por quê.
  - Se uma atualização do sistema já restaurou as fontes originais, cópias mais antigas não são colocadas por cima.
- **Limites.** As fontes incluídas só foram testadas em um console em inglês. Uma fonte sem os caracteres que o seu idioma precisa pode deixar caracteres faltando ou não mostrar texto nenhum; *Usar a fonte original* resolve isso. Arquivos de fonte podem ter até 6 MB.
- **Licenças.** Só Black Ops One e Shojumaru (SIL Open Font License 1.1) e Firecat (domínio público) são claramente livres. O que cada arquivo diz está em `third_party/fonts/NOTICE.txt`.

<a name="profile-pictures"></a>
## Fotos de perfil

A seção **Fotos de perfil** troca a imagem de qualquer usuário do console. Escolha o usuário, escolha uma imagem (envie uma ou pegue de um USB), recorte em quadrado e salve. O Home Screen Manager grava os quatro arquivos `avatar` que o console guarda para a imagem (`avatar64.dds` a `avatar440.dds`) na pasta desse usuário em `/system_data/priv/cache/profile/`, e um `online.json` com o nome de usuário se não houver um (os outros arquivos de imagem dessa pasta só são copiados e recolocados por **Usar o original**, nunca alterados). Os arquivos do próprio console são guardados na primeira vez; **Usar o original** os recoloca exatamente, e **Desfazer tudo** faz isso para todos os usuários. O console mostra a nova imagem quando a tela inicial volta (o botão PlayStation em um jogo, fechar um jogo); atualizar ou reiniciar também faz isso. Para um usuário conectado à PSN, o console pode sobrescrever a imagem de novo.

**Lista de várias fotos de perfil.** A parte de baixo da seção **Fotos de perfil** (**Lista de várias fotos de perfil**, com o mesmo layout da imagem única acima) serve para isto: **Adicionar à lista** junta até 12 imagens para um usuário (uma imagem recortada entra na lista na hora; o × tira uma). Toque em **Usar esta lista** e, com duas ou mais imagens na lista, o Home Screen Manager escolhe uma aleatória na hora e, a partir daí, grava em silêncio outra (escolhida ao acaso: cada imagem da lista aparece uma vez antes de qualquer uma se repetir) quando o Home Screen Manager inicia e quando um jogo inicia. O console mostra a nova imagem quando a tela inicial volta: o botão PlayStation no jogo, ou ao fechá-lo. Não é preciso reiniciar. **Parar de usar esta lista e usar a foto original** (ou **Usar a foto original** acima) desliga isso, recoloca a imagem do próprio console e mantém a lista.

<a name="clean-up-game-names"></a>
## Limpar nomes de jogos

Abra **Limpar nomes de jogos** para arrumar muitos nomes de uma vez. Marque as regras que quiser: remover &trade;, &reg; e &copy;, remover marcas de plataforma como (PS4) e (PS5), limpar espaços e **Corrigir letras maiúsculas**. Adicione suas próprias palavras e frases para remover, como "Remastered", em qualquer idioma, ou adicione uma das sugestões com um toque.

**Corrigir letras maiúsculas** muda nomes que estão todos em maiúsculas ou todos em minúsculas, então GOD OF WAR vira God of War. Em um nome que tem os dois tipos, só corrige palavras com quatro ou mais letras maiúsculas (RESIDENT EVIL requiem vira Resident Evil Requiem); palavras curtas em maiúsculas como GTA ou NBA não são alteradas. Palavrinhas (a, an, and, as, at, but, by, for, in, nor, of, on, or, the, to, up, vs) ficam em minúsculas, a não ser como primeira ou última palavra ou logo depois de dois-pontos ou travessão. Algarismos romanos ficam em maiúsculas, e palavras com números ficam como estão escritas. Fica desligado até você marcar. Em **Manter o nome como deve ser** você lista palavras que devem manter as maiúsculas que você escreve, como FIFA, NBA ou inFAMOUS (as sugestões estão a um toque, e você pode digitar as suas); a grafia da sua lista vale. A lista mostra cada nome que mudaria, o antigo ao lado do novo, com **Selecionar tudo** e **Desmarcar tudo**. Se dois jogos acabassem com o mesmo nome, você recebe um aviso e eles não ficam marcados. Nomes que ficariam vazios ou com mais de 64 caracteres são ignorados.

**Nomes que você alterou** lista cada jogo com o nome alterado, com o original, uma marca dizendo se a alteração foi da limpeza ou sua (manualmente) e um botão **Usar o original** em cada um (esse sempre volta ao nome do próprio console). Na prévia, um jogo que você renomeou manualmente antes mostra "Renomeado manualmente antes", e continua marcado para você poder desmarcar.

**Usar os nomes originais** só desfaz o que a limpeza alterou. Se a limpeza tiver arrumado um nome que você deu manualmente, você recebe o seu próprio nome de volta. Marque **Incluir também os nomes que mudei manualmente** ao lado do botão para voltar todos os nomes ao original. Uma linha embaixo do botão diz quantos nomes ele vai restaurar. Antes é feita uma cópia do banco de dados, e a tela inicial reinicia sozinha quando os nomes são salvos.

Nomes, imagens e planos de fundo personalizados continuam no lugar: quando o PS5 grava de volta o nome do próprio jogo (ele faz isso quando você inicia o jogo), o Home Screen Manager recoloca o seu em um instante.

<a name="start-up-options"></a>
## Opções de inicialização

As **Opções de inicialização** decidem o que o Home Screen Manager faz ao iniciar: se o menu abre no navegador do PS5 ou se ele só roda em segundo plano. Escolha uma das três opções. O menu mostra uma explicação curta embaixo da que estiver selecionada.

| Opção | O que acontece |
|---|---|
| **Abrir o menu** | O menu abre no navegador do PS5 toda vez que o Home Screen Manager inicia. |
| **Silencioso ao iniciar pelo Autoload** | A primeira inicialização depois que o PS5 liga (iniciada pelo Autoload) roda em silêncio, em segundo plano. Iniciar o Home Screen Manager de novo pelo Payload Manager, ou pelo ícone dele, abre o menu. |
| **Nunca abrir o menu** | O Home Screen Manager sempre roda em silêncio. Abra o menu de um celular ou PC em `http://<PS5-IP>:9797`, ou no navegador do PS5 em `http://127.0.0.1:9797`. |

Embaixo das três opções, a caixa **Não mostrar a notificação quando o Home Screen Manager inicia** desliga a mensagem "Home Screen Manager em execução" que o PS5 mostra a cada inicialização, inclusive a do jailbreak. Outras mensagens (como um aviso de atualização) não são afetadas.

**Silencioso ao iniciar pelo Autoload** é a melhor escolha se o Home Screen Manager estiver na sua lista do Autoload. Suas pastas, ícones ocultos, nomes e imagens são aplicados a cada inicialização de qualquer jeito, então o console não precisa abrir um navegador toda vez que liga.

<a name="export--import"></a>
## Exportar e importar

Abra **Exportar e importar** no menu para salvar em um só arquivo tudo o que o Home Screen Manager gerencia: suas pastas (com imagens e planos de fundo), os ícones que você ocultou, nomes, imagens e planos de fundo personalizados, a ordem da tela inicial e as configurações. Seus jogos não estão incluídos.

- **Exportar para o USB** grava `HomeScreenManager-backup-<data>.zip` na raiz de uma unidade. **Baixar neste celular ou PC** salva o mesmo arquivo ali.
- **Importar** lê uma cópia de segurança de um USB ou do seu celular ou PC, mostra o que há nela e só altera algo depois que você confirma. As pastas são adicionadas junto às que você já tem, os ícones ocultos e os nomes, imagens e planos de fundo personalizados são restaurados, e a sua ordem e configurações salvas são substituídas pelas da cópia. Jogos que não estão instalados são ignorados.
- Criar pastas usa o instalador do console, então uma importação pode levar até cerca de 10 minutos, dependendo do seu firmware. O menu mostra um contador e em qual pasta está, e a tela inicial é atualizada sozinha no fim.

<a name="playstation-5-app"></a>
## Aplicativo para PlayStation 5

A pasta `ps5app/` contém um pequeno aplicativo de PS5 (title ID PPSA97979) que inicia o Home Screen Manager e abre o menu dele, para que ele tenha seu próprio ícone na tela inicial. É um pacote de código-fonte: compile-o no Linux ou WSL com `ps5app/build.sh` (veja `ps5app/README.txt`). Para atualizar o aplicativo, compile e instale uma nova versão.

<a name="names-pictures-and-backgrounds"></a>
## Nomes, imagens e planos de fundo

Toque em **Editar** ao lado de qualquer jogo, aplicativo ou ícone do sistema:

- **Nome:** digite um novo nome, até 64 caracteres.
- **Imagem:** escolha uma imagem. Marque **Manter as partes transparentes** para manter as áreas transparentes de um PNG. Senão, elas recebem um fundo escuro.
- **Plano de fundo:** escolha uma imagem larga. O Home Screen Manager a salva no mesmo tamanho e formato do plano de fundo do próprio jogo, para a tela inicial lê-la do mesmo jeito. Salvar leva até 10 segundos.

Cada parte tem um botão **Usar o original**. Os arquivos do próprio jogo nunca são alterados: o Home Screen Manager só muda o que a tela inicial mostra, e guarda cada original antes.

<details>
<summary><b>Guia de imagens</b></summary>

<br>

**De onde vêm as imagens.** O Home Screen Manager copia a imagem que usa, então você pode desconectar a unidade depois.

- **USB:** coloque as imagens em qualquer lugar da unidade (até quatro pastas de profundidade) e toque em **Escolher do USB do PS5**. As capturas de tela do PS5 também aparecem.
- **Celular ou PC:** abra o menu em `http://<PS5-IP>:9797` e use o seletor de arquivos.
- **FTP:** coloque as imagens em `/data/homescreenmanager/pictures`.

| | |
|---|---|
| Formatos | PNG, JPG, BMP, GIF, TGA (até 32 MB). Converta HEIC e WebP para JPG antes. |
| Ícones | Quadrados, 512&times;512 ou maiores. Outros formatos são cortados a partir do centro. |
| Planos de fundo | Largos, 16:9, de preferência 3840&times;2160. Outros formatos são cortados a partir do centro. |
| Fotos do celular | São endireitadas automaticamente. |
| GIFs | O primeiro quadro é usado. Os ícones da tela inicial não reproduzem animação. |

</details>

<a name="rearrange-tiles-and-folders"></a>
## Reorganizar ícones e pastas

O PS5 ordena cada aba pelo que foi jogado mais recentemente e não permite reordenar manualmente. A lista da tela inicial mostra seus ícones nessa mesma ordem, e deixa você definir a sua no lugar dela.

1. Use as setas **▲ / ▼** de um ícone para movê-lo para antes ou depois na aba (os ícones ocultos ficam acinzentados no fim).
2. Toque em **Salvar ordem** e depois em **Atualizar a tela inicial agora**.
3. **Ordem automática** volta à ordenação por uso recente do PS5.

Como o PS5 reordena por uso recente, o Home Screen Manager reaplica sua ordem toda vez que roda, então **adicione-o ao Autoload** para mantê-la. Tudo é salvo e pode ser totalmente desfeito.

<a name="keep-folders-first"></a>
## Manter as pastas primeiro

Ligue **Manter as pastas primeiro** (em **Opções de pastas e ícones**) e suas pastas ficam nas primeiras posições da aba, antes de todos os jogos e aplicativos, mesmo depois de você jogar outra coisa. As pastas continuam se reordenando entre si: a que você abre vai para a frente das pastas (se você também tiver uma ordem salva, ela vai para a frente um momento depois, quando o Home Screen Manager olhar de novo). Um jogo em execução fica na frente das pastas até você fechá-lo. Um jogo oculto (um dentro de uma pasta, por exemplo) também continua à vista enquanto roda, para você poder fechá-lo pela linha inicial, e volta a ficar oculto depois que você o fecha (**Mostrar o jogo em execução** em **Opções de ocultar ícones** desliga isso). O Home Screen Manager mantém isso enquanto está rodando, então **adicione-o ao Autoload**. Desligue e a ordem do próprio PS5 volta. Toque em **Atualizar a tela inicial agora** (ou abra e feche qualquer jogo) para ver uma alteração.

**Outros aplicativos que alteram a tela inicial.** Aplicativos como PS4 Mount ou ShadowMountPlus registram jogos de novo, e o console então reorganiza os ícones enquanto eles trabalham: pastas podem aparecer na aba Mídia e jogos ocultos podem surgir por um instante. O Home Screen Manager espera o outro aplicativo terminar (um ícone de pasta que sumiu só é reinstalado depois de 45 segundos sumido e com o banco de dados da tela inicial quieto por 30 segundos), e depois coloca tudo de volta sozinho. Ele não reinicia a tela inicial, então abra e feche qualquer jogo ou pasta para redesenhá-la mais cedo.

<a name="renamed-from-home-hider"></a>
## Antes chamado Home Hider

Este projeto se chamava **Home Hider**. Na primeira vez que a versão renomeada inicia, ela move a pasta de dados de `/data/homehider` para `/data/homescreenmanager`: copia tudo (configurações, cópia de segurança original do banco de dados, imagens, registro), verifica cada arquivo e só então remove a pasta antiga. Se algo der errado, continua trabalhando com a pasta antiga e diz isso no registro. Suas pastas, ícones ocultos e a configuração de atualização continuam funcionando. Os ids dos seus ícones de pasta (`HHFD…`) e os nomes internos do código não mudaram. Uma entrada do Payload Manager ou do Autoload que ainda diz `HomeHider.elf` continua funcionando e é atualizada no lugar.

<a name="updating"></a>
## Atualização

O Home Screen Manager não se atualiza sozinho. As **Configurações de atualização** no menu podem consultar o GitHub (quando você abre essa seção, e ao iniciar se o botão de início estiver ligado) e mostram um aviso quando existe uma versão mais nova. Para atualizar, baixe a nova versão no GitHub e carregue-a do mesmo jeito que carregou a primeira (Payload Manager, ou o aplicativo de `ps5app/`).

<a name="undo"></a>
## Desfazer

| Para desfazer | Faça isto |
|---|---|
| Um ícone | **Mostrar**, ou **Editar > Usar o original…** |
| Tudo o que você ocultou | **Configurações avançadas > Mostrar tudo o que ocultei** |
| Tudo o que o Home Screen Manager alterou | **Configurações avançadas > Desfazer tudo o que alterei**. Desfaz pastas, ícones movidos, ordem, ícones ocultos, imagens, planos de fundo e nomes, e não mexe no resto do banco de dados |
| O banco de dados inteiro (último recurso) | **Configurações avançadas > Restaurar cópia de segurança original**, depois reinicie o PS5. Jogos excluídos desde a cópia podem voltar como ícones em branco que só o Modo de segurança > Reconstruir banco de dados remove |
| Sem o jailbreak | Modo de segurança > **Reconstruir banco de dados** |

A cópia de segurança do banco de dados da tela inicial feita na primeira execução fica em `/data/homescreenmanager/backup/app.db.original`.

<details>
<summary><b>Solução de problemas</b></summary>

<br>

| Problema | Solução |
|---|---|
| Uma alteração não aparece | Ocultar e pastas: abra e feche qualquer jogo, ou reinicie. Nomes, imagens e planos de fundo: **Atualizar a tela inicial agora**. |
| Uma pasta mostra "não foi possível conectar" | O Home Screen Manager não está rodando. Inicie-o, ou adicione-o ao Autoload. |
| Um aplicativo web em uma pasta mostra "não foi possível conectar" | O payload por trás dele (por exemplo, o Payload Manager) não está rodando. |
| O menu abre no Autoload | **Opções de inicialização > Silencioso ao iniciar pelo Autoload**. |
| "Escolher do USB do PS5" não encontra nada | Use exFAT ou FAT32, deixe as imagens a no máximo quatro pastas da raiz e toque em **Atualizar**. |
| Um plano de fundo "ainda não pode ser gravado" | Esse jogo usa um formato de textura incomum. |
| "A porta 9797 está ocupada" | Reinicie o PS5 e inicie o Home Screen Manager de novo. |
| Qualquer outra coisa | **Configurações avançadas > Diagnóstico** mostra um registro de cada etapa e listas dos ícones e pastas que não são jogos, e **Baixar o registro** o salva como arquivo de texto. Inclua-o quando abrir uma issue. |

</details>

<details>
<summary><b>Perguntas</b></summary>

<br>

**Ele apaga alguma coisa?** Não. Os jogos ocultos continuam instalados, e todo valor original é guardado para poder ser recolocado.

**As alterações continuam sem o jailbreak?** Sim. Só uma atualização do sistema ou Reconstruir banco de dados pode desfazê-las, e o Home Screen Manager as recoloca na próxima vez que rodar.

**GIFs ou planos de fundo podem ser animados?** Não. As imagens dos ícones e os planos de fundo são imagens estáticas.

**Por que a Biblioteca de jogos e a Biblioteca de aplicativos não podem ser ocultadas?** A própria tela inicial adiciona esses dois ícones.

**Posso usar pelo celular?** Sim. Abra `http://<PS5-IP>:9797` em qualquer dispositivo da mesma rede.

</details>

<a name="building-from-source"></a>
## Compilar a partir do código-fonte

Veja [BUILDING.md](../BUILDING.md) (em inglês). Ele explica a compilação para PS5, o conjunto de testes no computador (`make test`) e como funcionam as alterações na tela inicial.

<a name="credits"></a>
## Créditos

- [HomeHider](https://github.com/Euphoric-Dev/HomeHider) de Euphoric-Dev: desenvolvedor do HomeHider original, no qual este projeto se baseia
- [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk) de John Törnblom
- [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) de itsPLK
- Pesquisa sobre a tela inicial: [PS5-TabShifter](https://github.com/xvvulcanvx/PS5-TabShifter), [psgfx](https://github.com/elripalda/psgfx), [PS5 Art Swap](https://github.com/griches/PS5_ArtSwap) e a [PS5 Developer Wiki](https://www.psdevwiki.com/ps5/Title_ID)
- [SQLite](https://sqlite.org) e [stb](https://github.com/nothings/stb) (domínio público)
- Música da tela inicial: o codificador ATRAC9 é uma versão em C do que está no [Prospero Themes](https://github.com/Darkatek7/ProsperoThemes) de Darkatek7 (GPL-3.0-or-later), que por sua vez é uma versão do codificador de [Blaze414](https://github.com/Blaze414/ps5-theme) (GPL-3.0-or-later), baseado na [LibAtrac9](https://github.com/Thealexbarney/LibAtrac9) de Alex Barney (MIT). Os arquivos MP3 são lidos com o [minimp3](https://github.com/lieff/minimp3) de Lieff (CC0)
- [JailbreakStore](https://github.com/notmaj0r/JailbreakStore) (MIT) e [ProsperoMgr](https://github.com/notmaj0r/ProsperoMgr) (GPL-3.0) de notmaj0r
- [Welcome Hub Activator](https://github.com/ghost1372/WelcomeHubActivator) de ghost1372 (MIT) pelos valores do ícone de Boas-vindas
- Fundos animados: [LiveShell](https://github.com/ZiZc3/LiveShell) de ZiZc3 (GPL-3.0), construído com partes do [OnionHEN](https://github.com/aydencharles/onionHEN) (GPL-3.0)
- [PS5 Custom Tool Manager](https://github.com/NikoBellikJR31/PS5-Custom-Tool-Manager-) de NikoBellikJR31 por mostrar que a unidade das fontes pode ser alterada
- [PS3 Ultimate Toolbox](https://github.com/DeViL303/PS3_Ultimate_Toolbox) de DeViL303 pela coleção de fontes

<a name="license"></a>
## Licença

Copyright © 2026 lazyboy6791. O Home Screen Manager é uma versão modificada do [HomeHider](https://github.com/Euphoric-Dev/HomeHider) de Euphoric-Dev (GPL-3.0), alterada e renomeada em 2026.

O Home Screen Manager é software livre sob a **GNU General Public License v3.0** (veja [LICENSE](../LICENSE)).

<div align="center">
<sub>Use por sua conta e risco. O Home Screen Manager só altera o layout da tela inicial, guarda cópias de segurança e pode desfazer tudo o que faz.</sub>
</div>
