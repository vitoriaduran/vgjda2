#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>


#define MAX_STR 256
#define MAX_ARGS 32

typedef struct{
    char nome[MAX_STR];
    char progama[MAX_STR];
    char *args[MAX_ARGS];
    char arquivo_entrada[MAX_STR];
    char arquivo_saida[MAX_STR];
    int append;
    

}Task;

typedef struct{
    int job_id;
    char nome_tarefa[MAX_STR];
    pid_t pid;
}Job;

#define MAX_TASK 100
#define MAX_JOBS 100

Task tarefas[MAX_TASK];
int total_tarefas = 0;

Job jobs [MAX_JOBS];
int total_jobs = 0;

int total_jobs_id = 1;

Task* buscar_task(const char *nome){
    for (int i = 0; i < total_tarefas; i++){
        if(strcmp(tarefas[i].nome, nome)== 0){
            return &tarefas[i];
        }
    }
    return NULL;
}

int main(int argc, char *argv[]){
    FILE *entrada =  stdin;
    int modo_interativo = 1;

    //verifica a qtn de argumentos
    if (argc > 2){
        fprintf(stderr, "Uso: ./processflow [workflowFile]\n");
        return 1;
        
    }
    if (argc == 2){
        entrada =  fopen(argv[1], "r");
        if (entrada == NULL){
            perror("Erro ao abrir o arquivo workflow");
            return 1;
        }
        modo_interativo = 0;
    }
    
    char linha[MAX_STR];
    while(1){
        if (modo_interativo){
             printf("processflow> ");
             fflush(stdout);

        }

        if (fgets(linha, sizeof(linha), entrada) == NULL){
            if (modo_interativo){
                printf("\n Saindo do processflow... \n");
            
            }
            break;
        }

        if (!modo_interativo){
            printf("%s", linha);
        }

        linha[strcspn(linha, "\r\n")] = '\0'; // remove o \n
        if (strlen(linha) == 0 || linha[0] == '#'){ // ignora linha vazia e comentarios
            continue;
        }

        if (strlen(linha) == 0){ // ignora linha vazia
            continue;
        }

        // tratando o comando exit
        if (strcmp(linha, "exit") == 0){
            if (modo_interativo){
                printf("saindo do processflow... \n");
            }
            break;
        }

        char *comando = strtok(linha, " ");
        if (comando == NULL) continue;

        // trata o cadastro
        if (strcmp(comando, "task") == 0){
            char *nome = strtok(NULL, " ");
            char *progama = strtok(NULL, " ");
            
            // verifica se informou o nome e o programa
            if(nome && progama){
                Task *t = &tarefas[total_tarefas];
                strcpy(t->nome, nome);
                strcpy(t->progama, progama);

                // le argumentos adicionais
                t->args[0] = (char *)malloc(strlen(progama) + 1);
                strcpy(t->args[0], progama);

                int arg_idx = 1;
                char *arg = strtok(NULL, " ");

                //le os argumentos ate o final
                while (arg != NULL && arg_idx < MAX_ARGS - 1){
                    t->args[arg_idx] = (char *)malloc(strlen(arg) + 1);
                    strcpy(t->args[arg_idx], arg);

                    arg_idx++;
                    arg = strtok(NULL, " ");
                }
                t->args[arg_idx] = NULL;

                t->arquivo_entrada[0] = '\0';
                t->arquivo_saida[0] = '\0';
                t->append = 0;

                total_tarefas++;
                if (modo_interativo){
                    printf("Task '%s' cadastrada com sucesso.\n", nome);
                }
            }
            else{
                printf("Sintaxe incorreta. Uso: task <nome> <programa> [args...]\n");
            }

            continue;
        }
        else if(strcmp(comando, "run") == 0){
            char *nome_tarefa = strtok(NULL, " ");
            if (nome_tarefa){
                Task *t = buscar_task(nome_tarefa);
                if (t != NULL){
                    pid_t pid = fork();
                    if (pid == 0){
                        // processo filho executa o programa
                        execvp(t->progama, t->args);
                        perror("Erro ao executar o comando\n");
                        exit(EXIT_FAILURE);
                    }
                    else if (pid > 0){
                        // processo pai espera o filho terminar
                        int status;
                        waitpid(pid, &status, 0);
                    }
                    else{
                        perror("Erro no fork");
                    }
                } else {
                    printf("Task '%s' nao encontrada. \n", nome_tarefa);
                }
            } else {
                printf("Uso incorreto. Sintaxe: run <nome_da_task>\n");
            }
        } 
        //execuçao sequencial
        else if (strcmp(comando, "seq") == 0){
            char *nome_tarefa = strtok(NULL, " ");
            if (!nome_tarefa){
                printf("Uso incorreto. Sintaxe: seq <task1> [task2 ...]\n");
            }
            else{
                while(nome_tarefa != NULL){
                    Task *t = buscar_task(nome_tarefa);
                    if (t != NULL){
                        pid_t pid = fork();
                        if (pid == 0){
                            execvp(t->progama, t->args);
                            perror("Erro no execpv");
                            exit(EXIT_FAILURE);
                        }
                        else if(pid > 0){
                            int status;
                            waitpid(pid, &status, 0);
                        }
                        else{
                            perror("Erro no fork");
                        }
                    }
                    else{
                        printf("Task '%s' nao encontrada.\n",  nome_tarefa);

                    }
                    nome_tarefa =  strtok(NULL, " ");
                }
            }
        }
        //paralelo
        else if (strcmp(comando, "par") == 0){
            char *nome_tarefa =  strtok(NULL, " ");
            if (!nome_tarefa){
                printf("Uso incorreto. Sintaxe: seq <task1> [task2 ...]\n");
            }
            else{
                pid_t pids[MAX_TASK];
                int total_pids = 0;
                while(nome_tarefa != NULL){
                    Task *t = buscar_task(nome_tarefa);
                    if (t != NULL){
                
                        pid_t pid = fork();
                        if (pid == 0){
                            execvp(t->progama, t->args);
                            perror("Erro no execpv");
                            exit(EXIT_FAILURE);
                        }
                        else if (pid > 0){

                            pids[total_pids++] = pid;
                        }
                        else{
                            perror("Erro no fork");
                        }
                    
                    
                    }
                    else{
                        printf("Task '%s' nao encontrada.\n", nome_tarefa);
                    }
                    nome_tarefa = strtok(NULL, " ");
                }
                //pai roda esse loop para guardar a finalizaçao de cada um
                for (int i = 0; i < total_pids; i ++){
                    int status;
                    waitpid(pids[i], &status, 0 );
                }

            }
        }
        else if(strcmp(comando, "workdir") == 0){
            char *diretorio = strtok(NULL, " ");
            if (diretorio == NULL){
                printf("Uso incorreto. Sintaxe: workdir <diretorio>\n");
            }
            else if (chdir(diretorio) == 0){
                 printf("Diretorio de trabalho alterado para: %s\n", diretorio);
            }
            else{
                perror("Erro ao alterar o diretorio");
            }
        }
        else {
            printf("Comando desconhecido: %s\n", comando);
        }
    }
    if (!modo_interativo){
        fclose(entrada);
    }
    return 0;
}