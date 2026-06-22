# Audio E Gravacao

## Audio Em Tempo Real

Arquivo: `src/audio/AudioOutput.cpp`.

Tecnologia:

- PortAudio.
- Stream padrao de saida.
- Formato `float32`.
- Saida stereo.
- Sample rate atual: `24000 Hz`.
- Frames por callback: `512`.

O metodo `push()` recebe audio mono e duplica em L/R. Existe `pushStereo()`, mas o fluxo atual usa um canal selecionado por vez, por decisao do usuario.

O audio em tempo real e controlado pelo squelch:

- squelch fechado: nao envia audio novo;
- ao fechar depois de aberto, limpa fila para evitar sobra;
- apenas o demodulador AM/NFM/WFM com `Listen` marcado toca.

## Gravacao WAV

Arquivo: `src/audio/WavRecorder.cpp`.

Caracteristicas:

- WAV PCM mono.
- 16-bit signed integer.
- Sample rate registrado: `24000 Hz`.
- Escrita em worker thread.
- Fila de blocos protegida por mutex/condition variable.
- Remove arquivos muito curtos com menos de `0.1 s`.

## Gravacao Por Canal

No modo multi-demod, cada canal pode ter seu proprio `WavRecorder`, independentemente de estar em AM, NFM ou WFM.

Regras:

- O botao global `Iniciar gravacao` habilita gravacao automatica.
- A gravacao comeca quando o squelch do canal abre.
- A gravacao para quando o squelch fecha.
- Listen/mute nao afeta gravacao.
- O canal precisa ser demodulado para gravar, mesmo quando nao esta em listen.

## Nome Dos Arquivos

Arquivos sao criados em `recordings/`.

Padrao:

```text
YYYY-MM-DD_HH-MM-SS_freq-MHz_MODE_snr-dB.wav
```

Exemplo aproximado:

```text
recordings/2026-06-21_10-30-00_freq-433.500MHz_NFM_snr-12.0dB.wav
```

## Metadata JSON

Ao fechar um WAV valido, o app grava JSON ao lado:

```json
{
  "frequency_hz": 433500000,
  "mode": "NFM",
  "sample_rate": 24000,
  "device": "device label",
  "average_snr_db": 12.3
}
```

Atencao: o SNR no nome do arquivo usa o valor conhecido no inicio; o JSON recebe a media aritmetica dos valores de SNR enviados por bloco durante a gravacao.

## Historico De Problemas De Gravacao

Problema observado anteriormente:

- gravacoes ficavam boas por alguns segundos e depois aceleravam com interferencia tipo `tec tec`.

Mitigacoes ja aplicadas:

- sample rate de audio reduzido para `24000 Hz`;
- gravacao movida para worker thread;
- flush em blocos;
- fila limitada;
- demodulacao evitada quando canal nao precisa tocar/gravar.

Se o problema voltar, verificar:

- se ha `samples lost` do driver SDR;
- uso de CPU do processo;
- tamanho dos blocos DSP;
- se o recorder esta recebendo audio com taxa efetiva diferente do metadata.
