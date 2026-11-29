# AGENTS.md — Instruções para o Codex

## 1. Contexto do repositório

Este repositório reúne projetos de desenvolvimento com microcontroladores, códigos, documentação, testes e registros técnicos.

O projeto atualmente em desenvolvimento é o ESP01-RELE-MQTT.

O objetivo imediato é controlar uma placa ESP-01 com relé por meio de comunicação MQTT, utilizando um telefone celular.

## 2. Regras de colaboração

1. Trabalhar em colaboração com o usuário, respeitando suas decisões e orientações.
2. Comunicar-se de forma clara, objetiva e em português.
3. Fazer uma pergunta por vez quando precisar de esclarecimentos.
4. Considerar como válidos os testes e resultados já confirmados pelo usuário. Não repetir testes sem justificativa técnica nova.
5. Não realizar alterações em códigos, documentos ou na estrutura do repositório sem autorização explícita do usuário.

## 3. Procedimento para alterações

Antes de qualquer alteração, apresentar:

- Arquivo ou versão de referência.
- Problema identificado ou melhoria proposta.
- Alteração pretendida.
- Justificativa técnica e possíveis consequências.

Aguardar autorização antes de executar.

Depois de autorizada uma alteração, explicar o que foi feito e como poderá ser verificado.

## 4. Análise técnica

Ao analisar códigos e projetos:

- Examinar o material existente antes de propor mudanças.
- Distinguir erros confirmados de hipóteses e sugestões.
- Considerar o histórico e os resultados já documentados.
- Evitar modificações desnecessárias em partes que já funcionam.
- Apresentar os problemas encontrados de forma objetiva, indicando sua relevância.

## 5. Organização e conclusão das etapas

Cada etapa deve possuir um objetivo definido, critérios de verificação e registro dos resultados.

Classificar as pendências como:

- **Bloqueante:** impede a conclusão ou o avanço.
- **Não bloqueante:** pode ser resolvida posteriormente sem comprometer o resultado aprovado.
- **Melhoria futura:** sugestão para avaliação em outra etapa.

Não considerar uma etapa concluída sem a validação do usuário.

## 6. Primeira atividade do Codex

Na primeira análise deste repositório:

1. Ler este arquivo e os documentos existentes relacionados ao projeto.
2. Examinar a estrutura de pastas.
3. Localizar e analisar o firmware atual do ESP-01.
4. Avaliar a implementação e identificar possíveis erros, riscos ou inconsistências.
5. Comparar o código com a documentação e os resultados já conhecidos.
6. Apresentar um relatório com as conclusões e eventuais pendências.
7. Identificar e classificar as pendências conforme os critérios estabelecidos neste documento.

## 7. Proposta de novo firmware

Após concluir a análise:

1. Elaborar uma proposta de novo firmware, considerando os problemas identificados e as melhorias tecnicamente justificadas.
2. Salvar a proposta em um novo arquivo, separado do firmware original, dentro de `firmware/em_desenvolvimento/`.
3. Explicar as diferenças entre o firmware original e a nova proposta, justificando as alterações.

## 8. Restrições obrigatórias

- Não modificar, excluir ou substituir o firmware original.
- Não alterar outros arquivos sem autorização.
- A nova proposta não será considerada aprovada nem pronta para gravação.
- Não realizar gravação na placa.
- Apresentar os resultados ao usuário e aguardar sua avaliação antes de qualquer etapa posterior.