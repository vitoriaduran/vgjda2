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
int total_jobs;

int total_jobs_id = 1;

