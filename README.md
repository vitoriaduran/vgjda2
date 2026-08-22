# ProcessFlow - Orquestrador de Processos em C (POSIX)

## Descrição do Projeto
O **ProcessFlow** é um orquestrador e mini-shell desenvolvido em C que permite cadastrar, executar e gerenciar tarefas utilizando chamadas de sistema nativas do padrão POSIX (`fork`, `execvp`, `dup2`, `pipe`, `waitpid`).

## Ambiente de Desenvolvimento
- **Sistema Operacional:** Linux Ubuntu (via WSL2 no Windows 11)
- **Compilador:** GCC (`std=c99`)

## Arquivos do Projeto
- `processflow.c`: Código-fonte principal do orquestrador.
- `Makefile`: Automação para compilação e limpeza.
- `evidencias.log`: Registro completo da execução da bateria de testes.
- `teste1/`, `teste2/`, `teste3/`: Bateria de testes oficiais do professor.
- `README.md`: Instruções de compilação e execução.

## Como Compilar e Executar

### 1.Compilação

```bash
make clean
make

## Executar
Modo interativo:
./processflow

Modo workflow:
./processflow teste3/teste3-entrada.txt



