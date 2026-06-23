# UI E Configuracoes

A UI principal vive em `src/ui/MainWindow.cpp`. Ela nao executa regras de DSP nem possui threads de captura, demodulacao ou gravacao. Essas responsabilidades pertencem a `core::MonitorEngine`.

Eventos dos widgets atualizam o core por metodos publicos. O timer da UI consulta `MonitorSnapshot` e os status dos demoduladores para renderizar a tela. Esse contrato permite adicionar uma CLI como outro adaptador sobre o mesmo core.

## Controles Principais

- Device SoapySDR.
- Frequencia central em MHz.
- Sample rate por combo.
- Bandwidth por combo.
- Ganho por slider e spin.
- FFT size.
- Modo: AM, NFM, WFM, Auto.
- Auto Tune (mantem a selecao suavizada em `tunedHz_`, ainda sem aplicar essa frequencia aos demoduladores).
- Threshold do detector.
- Squelch global.
- Bandwidth AM/NFM/WFM em kHz.
- Botao toggle `Iniciar SDR` / `Parar SDR`.
- Botao independente `Iniciar gravacao` / `Parar gravacao`.
- Lista de sinais detectados.
- Tabela de demoduladores AM/NFM/WFM.
- FFT/waterfall clicavel.
- Log na tela.

## Abas

A lateral e dividida em:

- `Operacao`: controles RF, modo, detector, squelch, gravacao, sinais, demoduladores e log.
- `Configuracoes`: bandwidth AM/NFM/WFM e controles de custo visual da UI.

Controles de configuracao visual:

- `Refresh UI`: intervalo do timer Qt entre `50` e `2000 ms`;
- `Atualizar sinais`: habilita/desabilita a copia e recriacao da lista de sinais;
- `Mostrar FFT`: habilita/desabilita desenho da curva e grid;
- `Mostrar waterfall`: habilita/desabilita atualizacao e desenho da imagem waterfall.

Quando FFT e waterfall estao desabilitados, o DSP continua calculando FFT para deteccao, autosintonia e squelch, mas deixa de copiar o espectro para a UI e de renderiza-lo. Desabilitar a lista tambem evita copiar sinais estaveis para a thread Qt.

O controle `Auto Tune` atualiza apenas `tunedHz_`. O runtime multi-demod usa a frequencia de cada `DemodConfig`, por isso habilitar o controle ainda nao move o canal em listen nem altera a frequencia central do SDR.

## Locale Numerico

O app forca locale numerico C:

- em `main.cpp` com `std::setlocale(LC_NUMERIC, "C")`;
- em Qt com `QLocale::setDefault(QLocale::c())`;
- nos `QDoubleSpinBox` com locale C.

Todos os decimais devem aparecer com ponto.

## Presets De Device

A UI usa presets locais em `applyDeviceCapabilities()`. Isso foi escolhido porque probes SoapySDR em alguns devices, especialmente MiriSDR, podem travar ao selecionar device.

### RTL-SDR

- Frequencia: `24` a `1766` MHz.
- Sample rates: `1.024`, `1.8`, `2.048`, `2.4`, `2.56`, `2.88`, `3.2` MS/s.
- Ganho: `0` a `50` dB.
- Ganho default: `35` dB.
- Step de ganho: `1` dB.

### HackRF One

- Frequencia: `1` a `6000` MHz.
- Sample rates: `2.0`, `2.5`, `4.0`, `5.0`, `8.0`, `10.0`, `12.5`, `16.0`, `20.0` MS/s.
- Ganho: `0` a `76` dB.
- Ganho default: `32` dB.
- Step de ganho: `2` dB.

### MiriSDR / Mirics

- Frequencia: `0.15` a `1900` MHz.
- Sample rates: `2.048`, `2.4`, `3.2`, `4.0`, `6.0`, `8.0`, `10.0` MS/s.
- Ganho: `0` a `50` dB.
- Ganho default: `35` dB.
- Step de ganho: `1` dB.

Esse preset e selecionado quando os argumentos ou o label do device contem `miri`. Um SDRplay exposto com outro identificador pelo SoapySDR cai atualmente no preset `Custom`.

### Custom

- Frequencia: `24` a `1766` MHz.
- Sample rates: `0.25`, `0.5`, `1.0`, `1.024`, `1.8`, `2.0`, `2.048`, `2.4`, `2.5`, `2.56`, `2.88`, `3.2`, `4.0`, `5.0`, `6.0`, `8.0`, `10.0`, `12.5`, `16.0`, `20.0` MS/s.
- Ganho: `0` a `80` dB.
- Ganho default: `35` dB.
- Step de ganho: `1` dB.

## Bandwidth

O combo de bandwidth usa a mesma lista de sample rates do preset selecionado. Isso evita inputs livres que drivers podem rejeitar.

## FFT E Waterfall

O widget `SpectrumWaterfallWidget` desenha:

- FFT no terco superior;
- waterfall abaixo;
- eixo Y em dBFS de `0` a `-120`;
- eixo X em MHz;
- label da frequencia central.

Clique no waterfall/FFT:

- desliga autosintonia;
- sintoniza manualmente a frequencia clicada;
- move o demodulador selecionado para a frequencia clicada;
- se nenhum demodulador estiver selecionado, cria um demodulador manual e seleciona para listen.

## Tabela De Demoduladores

Colunas:

- `Listen`: checkbox manual para escolher qual canal ouvir.
- `Freq MHz`: editavel.
- `SQL`: squelch por canal.
- `Vol`: volume do canal no monitoramento.
- `Mode`: modo efetivo do canal.
- `SNR`: status.
- `PWR`: status.
- `Open`: status de squelch.

Regras:

- So um canal deve ser ouvido por vez.
- Gravacao nao depende do listen.
- O modo global define o demodulador usado em todos os canais: AM, NFM, WFM ou Auto.
- Novos canais nao devem roubar listen se ja ha canal selecionado.
- Se nenhum canal esta selecionado e o primeiro demodulador aparece, ele pode ser selecionado.
- Canais manuais criados por clique nao somem automaticamente quando o detector perde o sinal.

## Persistencia

O app usa `QSettings`.

Devem ser persistidos parametros editaveis pelo usuario, incluindo RF, DSP, modo, squelch e bandwidth dos demoduladores. Ao abrir novamente, o app deve restaurar as configuracoes anteriores quando possivel.

O intervalo de refresh e os toggles de lista, FFT e waterfall tambem sao persistidos.

Tambem sao persistidos os demoduladores existentes (frequencia, squelch, volume e origem manual/automatica) e o ID selecionado para listen. O device selecionado e o estado do botao de gravacao nao sao persistidos.
