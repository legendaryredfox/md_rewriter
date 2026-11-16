# md_rewriter: o que foi melhorado em relação ao original

**Idiomas:** [English](en.md) · [Português (Brasil)](pt-BR.md) · [Русский](ru.md) · [简体中文](zh-Hans.md) · [हिन्दी](hi.md) · [اردو](ur.md)

O projeto original (`Epicjoy/md_rewriter`, publicado em 2025-10-10) tinha o projeto da placa, o firmware 1.0 (Keil / CubeMX), um aplicativo Qt, pouca documentação e nenhum teste. Este projeto (2026-10-31 a 2026-11-14) mantém a placa, a licença e o comportamento de fábrica, e melhora tudo o que está em volta e dentro dela.

Como ler as marcas:

- **✔** testado na primeira unidade (2026-11-13): a placa, um cartucho original (só leitura) e dois cartuchos flash S29GL064N, um deles KY. Resultados: `docs/HWTEST.md`.
- **◇** está no código e passa nos testes no PC contra um modelo de chip, mas **nunca rodou em um chip**.
- Sem marca: não depende do hardware (documentação, ferramentas, testes).

## 1. Aplicativo (Qt 6)

| Original | Agora |
|----------|-------|
| Uma classe de janela de 800 linhas; protocolo, porta serial e tela misturados | Camadas: protocolo, sessão do dispositivo, analisador de fluxo, imagem de ROM, verificador, tabela de chips, interface. A janela e a linha de comando usam a mesma sessão |
| Arquivos de ROM de exatamente 512 K, 1 M, 2 M, 3 M ou 4 M | ROM de qualquer tamanho par até 4 MiB; arquivos `.smd` convertidos; avisos sobre o cabeçalho (✔ até 2 MiB); leitura e gravação de 8 MiB com o firmware 1.1 (◇) |
| Nenhuma conferência depois de gravar | O cartucho é lido de volta e comparado após cada gravação, ligado por padrão (✔) |
| O chip flash não é nomeado | Nome do chip pelo `FLASHID`; aviso quando o firmware 1.0 encontra um chip fora da lista; consulta CFI de chips desconhecidos (◇, só informação) |
| As operações vão até o fim | Botão Cancelar nas leituras e gravações, confirmação antes de toda operação destrutiva, aviso antes de gravar ou apagar acima de 2 MiB em cartuchos KY / FlashKit (✔) |
| Respostas curtas ou fragmentadas, cabo puxado e porta ocupada não são tratados | Tudo isso é tratado e testado; a sessão espera 250 ms depois do `detect`, porque o firmware 1.0 descarta os bytes que chegam nesse tempo (✔) |
| Sem ajuda | Guia do usuário embutido (**F1**): receitas, o que cada mensagem do registro significa, solução de problemas, com busca; em português e inglês |
| Aparência fixa | Segue o tema do sistema, claro ou escuro |
| Compilação no Linux feita à mão | `tools/build.sh`, pacote `.deb` (`tools/package-deb.sh`), entrada de menu e regras udev; instruções para pacotes de Windows e macOS |

## 2. Linha de comando (nova)

`mdrewriter-cli` roda a mesma sessão do aplicativo, para scripts e agentes de IA (`docs/CLI.md`):

- Saída `--json`, códigos de saída fixos (0 ok, 1 falhou, 2 uso, 3 sem dispositivo, 4 precisa de `--yes`, 5 erro de arquivo).
- Tudo o que altera o cartucho exige `--yes`; `--dry-run` confere argumentos e arquivos sem abrir a porta.
- Os arquivos são conferidos antes de abrir a porta; os arquivos de saída são gravados de forma atômica e nunca sobrescritos sem `--yes`.
- `write-rom` confere o chip antes e recusa o que sabe que vai falhar.
- Tenta o `connect` uma segunda vez, porque o firmware 1.0 ignora o primeiro depois que a porta é reaberta (✔).

## 3. Firmware 1.1 (novo, `firmware_1.1/`)

| Original (1.0) | Agora |
|----------------|-------|
| Só projeto Keil / CubeMX | GCC e um `Makefile`; compila com `make`; o código antigo fica congelado em `legacy_firmware/`, só com as correções da revisão (limites de vetores, `volatile`, esperas limitadas, sem avisos do compilador) |
| S29GL064N: grava só uma palavra sim, outra não; metade do cartucho fica em branco | Consulta do DQ7 depois de cada palavra gravada: gravação correta em **uma só passada**, 2 MiB em cerca de 79 s (✔) |
| Apaga 64 KiB de uma vez | Apaga em passos de 8 KiB abaixo de 64 KiB, porque o cartucho KY tem oito setores de 8 KiB no começo e apagar 64 KiB deixou 56.544 bytes sujos (✔) |
| Poucos chips | Nomeia o S29GL064N sozinho (✔); acrescenta SST39VF6401B / 6402B, M29W320, MX29LV320 e MX29L3211 (◇), um segundo conjunto de comandos (AMD com desbloqueio `5555h/2AAAh`) e um Intel / Sharp (◇) |
| Leitura de ROM até 4 MiB | Leitura de 8 MiB, gravação de até 8 MiB, apagamento de bloco `50h` para SST39VF320x, leitura de cartucho SSF2 com troca de bancos, consulta CFI (tudo ◇) |
| Não se anuncia | `FWVER:` anuncia a versão, e o aplicativo só oferece 8 MiB quando é seguro |
| Um apagamento que termina entre duas leituras de status podia falhar | Corrigido (o modelo no PC achou o erro do DQ5) |
| Gravação com buffer de escrita opcional | Incluída, **desligada** por padrão (◇) |

O firmware 1.1.0 tem 30.112 bytes e está publicado na release. **Atualizar exige um ST-Link V2 nos pontos SWD: a placa não tem atualização por USB** (✔).

## 4. Testes e qualidade

- Cerca de 150 testes automáticos do aplicativo: unitários (protocolo, tamanhos, analisador, comparação), integração contra um **firmware simulado** (respostas fragmentadas, falhas, cancelamento), linha de comando, guia embutido (as mensagens e teclas citadas precisam existir) e ponta a ponta (janela real, porta serial real em um pseudo-terminal; Linux).
- Testes do firmware no PC: o **`MD.c` real** compilado contra um modelo de chip flash (centenas de verificações), nos dois modos de consulta, mais o `check.sh` (avisos do compilador e `cppcheck`).
- Suíte de bancada somente leitura `tools/hwtest/hwtest.py`: lista fixa de comandos de leitura, recusa `--yes`, registra hashes e tempos.
- Cada descoberta de bancada virou documento e teste.

## 5. Ferramentas (novas)

| Ferramenta | O que faz |
|------------|-----------|
| `tools/swd/swd.sh` | faz backup, grava e verifica o firmware por SWD, com novas tentativas quando o contato falha; sempre exige a leitura de conferência |
| `tools/repair-write-fw10.py` | repara um cartucho gravado pelo firmware 1.0: grava só as palavras que faltam, repete até a leitura ser igual ao arquivo, nunca apaga |
| `tools/hwtest/hwtest.py` | testes de bancada somente leitura (`host`, `nocart`, `cart`) |
| `tools/build.sh`, `tools/package-deb.sh`, `tools/check-firmware.sh` | compilar, empacotar e verificar |

## 6. Documentação (nova)

- README e o guia passo a passo (da caixa ao primeiro jogo: soldagem, montagem, firmware 1.1, testes, o limite de 2 MiB) em **seis idiomas**: português, inglês, russo, chinês, hindi e urdu.
- Como ligar o ST-Link V2 aos pontos SWD, com o mapa de pinos do ST-Link original e dos clones USB.
- `docs/`: protocolo (`PROTOCOL.md`), linha de comando (`CLI.md`), especificação e plano, matriz de suporte a cartuchos (`CART_SUPPORT.md`), notas do KY (`KY_SUPPORT.md`), revisão da PCB (`HARDWARE_REVIEW.md`), resultados de bancada (`HWTEST.md`) e o roteiro da sessão SWD (`SWD_SESSION.md`).
- Licença MIT.

## 7. O que se aprendeu na unidade real (conhecimento novo)

- O chip da primeira unidade é um **STM32F103xE** (512 KiB), não o F103VB dos arquivos do projeto; o firmware de fábrica não tem proteção de leitura e pode ser copiado.
- **Não há atualização por USB** (CDC simples, sem DFU): é preciso usar SWD.
- O firmware 1.0 ignora um `connect` logo depois da reabertura da porta, descarta bytes por 100 ms depois do `detect` e grava só uma palavra sim, outra não no S29GL064N.
- Nem o autoselect nem o CFI distinguem os layouts de setores (mesmo ID `017E` nos dois cartuchos); por isso ID e CFI servem só como informação.
- **Cartuchos flash da família KY / FlashKit comportam no máximo 2 MiB**: o decodificador de endereços (74HC139) seleciona a flash só abaixo de 2 MiB e a SRAM de saves acima disso. É como o cartucho é construído, não é limite do dumper (✔, com experimentos).
- Revisão da PCB V1.0: o defeito principal é a falta dos resistores de 5,1 kΩ no USB-C (use cabo USB-A para USB-C), além de metadados errados, BOM desatualizada, pontos SWD sem identificação, sem NRST e sem proteção ESD. O retrabalho da PCB foi cancelado; as ideias de hardware foram para o projeto irmão `oscr_minimal`.
- Cartuchos gravados com o firmware 1.1 rodaram em um Mega Drive de verdade (✔).

## 8. O que não mudou e o que continua em aberto

- A placa é a mesma V1.0: nenhuma correção de PCB foi feita.
- A maioria dos chips e mappers extras (◇) nunca rodou em hardware. Lock-on, Open EverDrive, EverDrive v2, Magistr-16, MX26L6420, SVP, Sharp LH28F320BJE e Toshiba TC58FVT160F não estão implementados (os dois últimos foram recusados por falta de dados confirmados no datasheet); veja `docs/CART_SUPPORT.md`.
- Não testados: gravação com buffer de escrita, gravar o save em cartucho flash, queda de energia ou cabo puxado durante a gravação, chips de outras marcas.
- Gravar ou apagar acima de 2 MiB só funciona em cartuchos sem o decodificador FlashKit.
- A interface está em inglês e português; a interface em chinês do original não foi mantida.
