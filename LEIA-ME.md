# Master Sample

Plugin de samples com IA. Você descreve o som em português, a IA gera e o plugin ajusta o áudio ao bpm e ao compasso da sessão.

Formatos: AU (Logic Pro), VST3 (Reaper e outras) e app separado (Pro Tools).

## Instalar

1. Descompacte a pasta.
2. Abra o Terminal, digite `bash ` (com o espaço no fim), arraste o arquivo `Instalar.command` para a janela e aperte Enter.
3. Se o Mac pedir as ferramentas da Apple, clique em Instalar e repita o passo 2 quando terminar.
4. Feche e abra a DAW.

Precisa de internet e de uns 5 GB livres. O plugin é montado no próprio Mac.

## Ligar a IA

Abra Ajustes (ícone no canto direito), escolha o serviço, clique em Criar chave e cole a chave.

- **Stable Audio 3**, pela fal.ai: loops de até 2 minutos.
- **ElevenLabs Sound Effects**: trechos de até 30 segundos.

Os dois são pagos por geração, direto na sua conta deles. A chave fica só neste Mac, no arquivo `~/Library/Application Support/Master Sample/ajustes.json`.

## Usar

- **Logic:** crie uma pista de instrumento e escolha AU Instruments > Master > Master Sample.
- **Reaper:** adicione `VST3i: Master Sample` numa pista.
- Digite o som. Enquanto você digita, a lista mostra o que já existe na sua biblioteca. Enter gera novos.
- Com a DAW tocando, o loop entra no lugar certo do compasso.
- Arraste a linha do sample para a pista, na cabeça de um compasso.
- Por MIDI: a tecla segura o loop; em One-shot e Efeito, o Dó central toca no tom original e as outras teclas afinam.

Se o andamento mudar, o plugin refaz o sample escolhido a partir do original. O áudio que você já arrastou para a pista não muda sozinho: arraste de novo.

### Pro Tools

O Pro Tools só aceita plugins AAX assinados pela Avid, então use o app `Master Sample` (em Aplicativos, na sua pasta de usuário):

1. No app Configuração de Áudio e MIDI do Mac, abra o Estúdio MIDI, depois o Driver IAC, e marque "Dispositivo on-line".
2. No Pro Tools, em Setup > MIDI > MIDI Beat Clock, marque o IAC.
3. No Master Sample, em Options > Audio/MIDI Settings, marque o IAC em MIDI Input.

O andamento passa a seguir o Pro Tools. O compasso você escolhe clicando nele. Sem MIDI Clock, clique no bpm e digite.

## Conferir a sincronia sem gastar

Ajustes > Tocar loop de teste. Ligue o metrônomo da DAW: os dois têm que bater juntos.

## Onde ficam os arquivos

`Música/Master Sample`, separados por categoria, em WAV 24 bits. Os originais da IA ficam na subpasta oculta `.dados`.

## Testes

`cmake -B obra -DJUCE_DIR=... -DMS_TESTS=ON`, depois `tests/mock.py` (imita os serviços de IA) e `MsTests`.

## Licenças

JUCE 8 (AGPLv3 ou licença JUCE; se for vender o plugin, confira a licença em juce.com), Signalsmith Stretch (MIT), fontes Inter e Chakra Petch (OFL).
