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
    char programa[MAX_STR];
    char *args[MAX_ARGS];
    char arquivo_entrada[MAX_STR];
    char arquivo_saida[MAX_STR];
    int append;
    

}Task;

typedef struct{
    int job_id;
    char nome_tarefa[MAX_STR];
    pid_t pid;
    int rodando;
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

// Remove aspas simples e duplas do início/fim da string
//void remover_aspas(char *str) {
    //if (str == NULL) return;
    //size_t len = strlen(str);
    //if (len >= 2 && ((str[0] == '"' && str[len - 1] == '"') || (str[0] == '\'' && str[len - 1] == '\''))) {
       // memmove(str, str + 1, len - 2);
       // str[len - 2] = '\0';
    //}
//}

//funcao para limpar memoria alocada para os argumentis das tasks
void limpar_memoria_tasks(){
    for (int i = 0; i < total_tarefas; i++){
        for (int j = 0; tarefas[i].args[j] != NULL; j++){
            free(tarefas[i].args[j]);
            tarefas[i].args[j] = NULL;
        }
    }
}

// Funçao auxiliar  para exectar a task aplicando os redirecionamentos no filho
pid_t executar_task(Task *t){
    pid_t pid =  fork();
    if (pid < 0 ){
        perror ("Erro no fork");
        return -1;
    }

    //processo filho
    if (pid == 0){
        if (t->arquivo_entrada[0] !=  '\0'){
            int fd_in = open(t->arquivo_entrada, O_RDONLY);
            if (fd_in < 0){
                perror("Erro ao abrir arquivo de entrada");
                exit (EXIT_FAILURE);
            }
            dup2(fd_in, STDIN_FILENO); //redireciona stdin para o arquivo
            close (fd_in);
        }

        if (t -> arquivo_saida[0] != '\0'){
            int fd_out;
            if (t -> append){
                //abre para escrita, se nao existir e anexa ao final
                fd_out = open(t->arquivo_saida, O_WRONLY | O_CREAT | O_APPEND, 0644);

            }
            else{
                //abre para escrita, cria se nao existir e limpa/sobrescreve o conteudo
                fd_out = open (t->arquivo_saida, O_WRONLY | O_CREAT | O_TRUNC, 0644);

            }
            if (fd_out < 0){
                perror("Erro ao abrir o arquivo de saida");
                exit(EXIT_FAILURE);
            }
            dup2(fd_out, STDOUT_FILENO);
            close(fd_out);
        }
        execvp(t->programa, t->args);
        fprintf(stderr, "Erro ao executar o programa '%s': ", t->programa);
        perror("");
        exit (EXIT_FAILURE);
    }
    return pid; //retorna o pid para o processo pai

}

//funcao que gerencia o encadeamento das tarefas via pipe
void executar_pipe(Task **tasks_pipe, int count){
    //se tem menos de 2 pipes, nao pode funcionar
    if (count < 2){
        printf("Uso incorreto. Sintaxe: run pipe <task1> <task2> [task3 ...]\n");
        return;
    }

    //matriz para armazenar 
    int pipes[count -1][2];

    //cria todos os pipes antes do sistema fazer o fork
    for (int i = 0; i< count -1; i++){
        if (pipe(pipes[i]) < 0){
            perror("Erro ao criar o pipe");
            return;
        }
    }
    //guarda o pid de cada processo filho
    pid_t pids[MAX_TASK];

    //loop principal: cria um processo filho para cada tarefa
    for (int i = 0; i < count; i++){
        pids[i] = fork();
        if (pids[i] < 0){
            perror("Erro no fork do pipe");
            return;
        }

        //executado pelo filho
        if(pids[i] == 0){
            //se nao for a primeira tarefa, ela deve ler a entrada do pipe anterior
            if ( i > 0){
                dup2(pipes[i - 1][0], STDIN_FILENO);
            }
            //se nao for a ultima tarefa deve manter a saida para o proximo pipe
            if (i < count -1){
                dup2(pipes[i][1], STDOUT_FILENO);
            }
            // o filho precisa fechar as pontas originais herdada pelo pipe
            for (int j = 0; j < count - 1; j++){
                close(pipes[j][0]); //fecha o lado de leitura
                close(pipes[j][1]); // fecha o lado de escrita
            }

            //trata o redirecionamento opcional de arq entrada se o usuario fizer append, input
            if (tasks_pipe[i] -> arquivo_entrada[0] != '\0'){
                int fd_in = open(tasks_pipe[i] -> arquivo_entrada, O_RDONLY);
                if (fd_in >= 0){
                    dup2(fd_in, STDIN_FILENO); //redireciona stdin para o arquivo
                    close(fd_in);
                }
                else{
                    fprintf(stderr, "Erro ao abrir entrada no pipe: ");
                    perror("");
                    exit(EXIT_FAILURE);
                }
            }
            // Trata o redirecionamento opcional de arquivo de saida se o usuario fizer  
            if (tasks_pipe[i]->arquivo_saida[0] != '\0') {
                //define as flags: modo escrita, cria arquivo se nao existir e decide se anexa ou sobrescreve
                int flags = O_WRONLY | O_CREAT | (tasks_pipe[i]->append ? O_APPEND : O_TRUNC);
                int fd_out = open(tasks_pipe[i]->arquivo_saida, flags, 0644); // Abre com permissão de leitura/escrita
                if (fd_out >= 0) { 
                    dup2(fd_out, STDOUT_FILENO); // Redireciona STDOUT para o arquivo
                    close(fd_out);
                }
                else{
                    fprintf(stderr, "Erro ao abrir arquivo de saida no pipe: ");
                    perror("");
                    exit(EXIT_FAILURE);
                }
            }
            execvp(tasks_pipe[i] -> programa, tasks_pipe[i]-> args);
            perror("Erro ao executar progama no pipe");
            exit(EXIT_FAILURE);
        }
    }
    //codigo executado pelo processo pai
    //fecha todas as extremidade do pipe
    for (int i = 0; i< count - 1; i++){
        close(pipes[i][0]);
        close(pipes[i][1]);
    }

    //o pai aguarda a finalizaçao de cada processo filho
    for (int i = 0; i < count; i++){
        int status;
        waitpid(pids[i], &status, 0);
        //reporta falha sem derrubar o shell
        if (WIFEXITED(status) && WEXITSTATUS(status) != 0) {
            fprintf(stderr, "Erro: Tarefa '%s' encerrou com codigo de erro %d\n", tasks_pipe[i]->nome, WEXITSTATUS(status));
        }
    }


}

//funcao responsavel por iniciar uma tarefa em segundo plano(backgroun)
void executar_start(char *nome_tarefa){
    Task *t = buscar_task(nome_tarefa);

    if (t == NULL){
        printf("Erro: Task '%s' nao encontrada.\n", nome_tarefa);
        return;
    }

    //verifica se a lista de controle do background atingiu a capacidade maxima
    if (total_jobs >= MAX_JOBS){
        printf("Erro: Limite maximo de jobs atingido.\n");
        return;
    }

    //vai criar o processo filho
    pid_t pid = executar_task(t);
    if (pid > 0){
        //atribui um id unico ao job
        jobs[total_jobs].job_id = total_jobs_id++;

        //salva o pid real do processo gerado pelo SO
        jobs[total_jobs].pid = pid;
        strcpy(jobs[total_jobs].nome_tarefa, nome_tarefa);

        jobs[total_jobs].rodando = 1; //esta rodando
        printf("[%d] %d\n", jobs[total_jobs].job_id, pid);
        total_jobs++;
    }
}

//lista os processos rodando em background e atualiza o estado deles
void listar_jobs(){
    for (int i = 0; i < total_jobs; i++){
        if (jobs[i].rodando){
            int status;
            //retorna 0 se o processo ainda esta rodando ou PID se finalizou
            pid_t res = waitpid(jobs[i].pid, &status, WNOHANG); //WNOHANG consulta o SO sobre o estado do PID

            //se for maior que zero terminou recentemente
            if (res > 0){
                jobs[i].rodando = 0; //atualiza para o status de concluido
                if (WIFEXITED(status) && WEXITSTATUS(status) != 0) {
                    fprintf(stderr, "Erro: Job [%d] '%s' encerrou com codigo de erro %d\n",
                    jobs[i].job_id, jobs[i].nome_tarefa, WEXITSTATUS(status));
                }
            }
        }
        printf("[%d] PID %d\t%s\t%s\n", jobs[i].job_id, jobs[i].pid, jobs[i].rodando ? "Running" : "Done",jobs[i].nome_tarefa );
    }
}

//faz o shell guarda a conclusao de um job especifico
void executar_wait(int job_id){
    int encontrado = 0; //ve se o id foi encontrado
    for (int i = 0; i < total_jobs; i++){
        if (jobs[i].job_id == job_id){
            encontrado = 1;

            //se ainda estiver rodando
            if(jobs[i].rodando){
                int status;
                waitpid(jobs[i].pid, &status, 0);
                //reporta falha sem derrubar o shell
                if (WIFEXITED(status) && WEXITSTATUS(status) != 0) {
                    fprintf(stderr, "Erro: Tarefa '%s' encerrou com codigo de erro %d\n", jobs[i].nome_tarefa, WEXITSTATUS(status));
                }
                jobs[i].rodando = 0;

            }
            break;
        }
    }
    if (!encontrado){
        printf("Erro: Job [%d] nao encontrado.\n", job_id);
    }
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

        // tratando o comando exit
        if (strcmp(linha, "exit") == 0){
            if (modo_interativo){
                printf("saindo do processflow... \n");
            }
            break;
        }

        char *comando = strtok(linha, " \t");
        if (comando == NULL) continue;

        // trata o cadastro
        if (strcmp(comando, "task") == 0){
            char *nome = strtok(NULL, " \t");
            char *programa = strtok(NULL, " \t");
        
            // verifica se informou o nome e o programa
            if(nome && programa){
                Task *t = buscar_task(nome);
                int e_nova = 0;
                if (t!=NULL){
                    //task existe, entao libera os argumentos antgos antes de sobrescrever
                    for (int j = 0; t->args[j] != NULL; j++){
                        free(t->args[j]);
                        t->args[j] = NULL;
                    }
                    printf("Aviso: Task '%s' ja existia e foi sobrescrita.\n", nome);
                }else{
                    if (total_tarefas >= MAX_TASK) {
                        printf("Erro: Limite maximo de tarefas atingido.\n");
                        continue;
                    }
                    t = &tarefas[total_tarefas];
                    e_nova = 1;
                }
                strcpy(t->nome, nome);
                strcpy(t->programa, programa);

                // le argumentos adicionais
                t->args[0] = (char *)malloc(strlen(programa) + 1);
                strcpy(t->args[0], programa);

                int arg_idx = 1;
                //pega o resto da linha de uma vez(sem quebrer por espaco)
                char *resto = strtok(NULL, "");

                if (resto != NULL){
                    char *p = resto;
                    while (*p != '\0' && arg_idx < MAX_ARGS - 1){
                         while (*p == ' ' || *p == '\t') p++; // pula espacos
                                if (*p == '\0'){
                                    break;
                                } 
                                char *inicio;
                                int tamanho;

                                if (*p == '"' || *p == '\''){
                                    char aspas = *p;
                                    p++;
                                    inicio = p;
                                    while (*p != '\0' && *p != aspas){
                                        p++;
                                    }
                                    tamanho = p - inicio;
                                    if (*p == aspas){
                                        p++; // pula a aspa de fechamento
                                    }
                                } else {
                                    inicio = p;
                                    while (*p != '\0' && *p != ' ' && *p != '\t'){
                                        p++;
                                    }
                                    tamanho = p - inicio;
                                }

                                t->args[arg_idx] = (char *)malloc(tamanho + 1);
                                strncpy(t->args[arg_idx], inicio, tamanho);
                                t->args[arg_idx][tamanho] = '\0';
                                arg_idx++;
                    }
                }
                t->args[arg_idx] = NULL;
                t->arquivo_entrada[0] = '\0';
                t->arquivo_saida[0] = '\0';
                t->append = 0;

                if (e_nova)total_tarefas++;
                if (modo_interativo){
                    printf("Task '%s' cadastrada com sucesso.\n", nome);
                }
            }
            else{
                printf("Sintaxe incorreta. Uso: task <nome> <programa> [args...]\n");
            }

            continue;
        }

        //REDIRECIONAMENTO: input, output e append
        else if (strcmp(comando, "input") == 0){
            char *nome_t = strtok(NULL, " \t");
            char *arq = strtok(NULL, " \t");
            Task *t = buscar_task(nome_t);

            if (t && arq){
                strcpy(t->arquivo_entrada, arq);
            }else{
                printf("Uso incorreto. Sintaxe: input <task> <arquivo>\n");
            }
        }
        else if (strcmp(comando, "output") == 0){
            char *nome_t = strtok(NULL, " \t");
            char *arq = strtok (NULL, " \t");
            Task *t  = buscar_task(nome_t);

            if (t && arq){
                strcpy(t->arquivo_saida, arq);
                t->append = 0;
            }
            else{
                printf("Uso incorreto. Sintaxe: output <task> <arquivo>\n");
            }
        }
        else if(strcmp(comando, "append") == 0){
            char *nome_t = strtok(NULL, " \t");
            char *arq =  strtok(NULL, " \t");
            Task *t = buscar_task(nome_t);

            if (t && arq){
                strcpy(t->arquivo_saida, arq);
                t->append = 1;
            }
            else{
                printf("Uso incorreto. Sintaxe: append <task> <arquivo>\n");
            }
        }

       // Comando run
        else if (strcmp(comando, "run") == 0) {
            char *subcomando = strtok(NULL, " \t");

            if (subcomando == NULL) {
                printf("Uso incorreto. Sintaxe:\n");
                printf("  run <tarefa>\n");
                printf("  run sequential <tarefa1> [tarefa2 ...]\n");
                printf("  run parallel <tarefa1> [tarefa2 ...]\n");
                printf("  run pipe <tarefa1> <tarefa2> [tarefa3 ...]\n");
                continue;
            }

            // 1. Execucao SEQUENCIAL
            if (strcmp(subcomando, "sequential") == 0) {
                char *nome_tarefa = strtok(NULL, " \t");
                if (!nome_tarefa) {
                    printf("Uso incorreto. Sintaxe: run sequential <tarefa1> [tarefa2 ...]\n");
                } else {
                    while (nome_tarefa != NULL) {
                        Task *t = buscar_task(nome_tarefa);
                        if (t != NULL) {
                            pid_t pid = executar_task(t);
                            if (pid > 0) {
                                int status;
                                waitpid(pid, &status, 0);
                                //reporta falha sem derrubar o shell
                                if (WIFEXITED(status) && WEXITSTATUS(status) != 0) {
                                    fprintf(stderr, "Erro: Tarefa '%s' encerrou com codigo de erro %d\n", nome_tarefa, WEXITSTATUS(status));
                                }
                            }
                        } else {
                            printf("Erro: Task '%s' nao encontrada.\n", nome_tarefa);
                        }
                        nome_tarefa = strtok(NULL, " \t");
                    }
                }
            }
            // 2. Execucao PARALELA
            else if (strcmp(subcomando, "parallel") == 0) {
                char *nome_tarefa = strtok(NULL, " \t");
                if (!nome_tarefa) {
                    printf("Uso incorreto. Sintaxe: run parallel <tarefa1> [tarefa2 ...]\n");
                } else {
                    pid_t pids[MAX_TASK];
                    int total_pids = 0;

                    while (nome_tarefa != NULL) {
                        Task *t = buscar_task(nome_tarefa);
                        if (t != NULL) {
                            pid_t pid = executar_task(t);
                            if (pid > 0) {
                                pids[total_pids++] = pid;
                            }
                        } else {
                            printf("Erro: Task '%s' nao encontrada.\n", nome_tarefa);
                        }
                        nome_tarefa = strtok(NULL, " \t");
                    }

                    for (int i = 0; i < total_pids; i++) {
                        int status;
                        waitpid(pids[i], &status, 0);
                        //reporta falha sem derrubar o shell
                        if (WIFEXITED(status) && WEXITSTATUS(status) != 0) {
                            fprintf(stderr, "Erro: Tarefa '%d' encerrou com codigo de erro %d\n", pids[i], WEXITSTATUS(status));
                        }
                    }
                }
            }
            // 3. Execucao em PIPE
            else if (strcmp(subcomando, "pipe") == 0) {
                Task *tasks_pipe[MAX_TASK];
                int count = 0;

                char *nome_tarefa = strtok(NULL, " \t");
                while (nome_tarefa != NULL && count < MAX_TASK) {
                    Task *t = buscar_task(nome_tarefa);
                    if (t != NULL) {
                        tasks_pipe[count++] = t;
                    } else {
                        printf("Erro: Task '%s' nao encontrada.\n", nome_tarefa);
                    }
                    nome_tarefa = strtok(NULL, " \t");
                }

                if (count >= 2) {
                    executar_pipe(tasks_pipe, count);
                } else {
                    printf("Erro: O pipe requer pelo menos 2 tarefas validas.\n");
                }
            }
            // 4. Execucao simples run <nome_tarefa>
            else {
                Task *t = buscar_task(subcomando);
                if (t != NULL) {
                    pid_t pid = executar_task(t);
                    if (pid > 0) {
                        int status;
                        waitpid(pid, &status, 0);
                        if (WIFEXITED(status) && WEXITSTATUS(status) != 0) {
                            fprintf(stderr, "Erro: Tarefa '%s' encerrou com codigo de erro %d\n", subcomando, WEXITSTATUS(status));
                        }
                    }
                } else {
                    printf("Erro: Task '%s' nao encontrada.\n", subcomando);
                }
            }
        }
        //background
        else if(strcmp(comando, "start") == 0){
            char *nome_t = strtok(NULL, " \t");
            if (nome_t){
                executar_start(nome_t);
            }else{
                printf("Uso incorreto. Sintaxe: start <tarefa>\n");
            }
        }
        else if (strcmp(comando, "jobs") == 0){
            listar_jobs();
        }
        else if (strcmp(comando, "wait")==0){
            char *id_str = strtok(NULL, " \t");
            if(id_str){
                int id = atoi(id_str); //converte um texto para um inteiro 
                executar_wait(id);
            }
            else{
                printf("Uso incorreto. Sintaxe: wait <jobId>\n");
            }
            
        }

        // Alteracao do diretorio de Trabalho
        else if (strcmp(comando, "workdir") == 0) {
            char *diretorio = strtok(NULL, " \t");

            if (diretorio == NULL) {
                printf("Uso incorreto. Sintaxe: workdir <diretorio>\n");

            } else if (chdir(diretorio) == 0) {
                printf("Diretorio de trabalho alterado para: %s\n", diretorio);

            } else {
                perror("Erro ao alterar o diretorio");
            }
        }
        else {
            printf("Comando desconhecido: %s\n", comando);
        }
    }

    limpar_memoria_tasks();

    if (!modo_interativo) {
        fclose(entrada);
    }

    return 0;
}