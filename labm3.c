#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <sys/time.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <semaphore.h>
#include <math.h>
#include <string.h>

#define MAX_PROCESSES 8 

typedef struct {
    int N, M;
    int **A;   
    int **B;  
    int **R;  
    int completed_processes;  
    sem_t mutex_contador;   
} shared_data_t;

shared_data_t *shared_data = NULL;
int shm_fd;
size_t total_shared_size;

double get_time() {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec + tv.tv_usec / 1000000.0;
}

void crear_memoria_compartida(int N, int M) {
    total_shared_size = sizeof(shared_data_t) + 
                       (N * M + M * N + N * N) * sizeof(int) +  
                       (N + M + N) * sizeof(int*);           
    
    printf("Creando memoria compartida de %.2f MB\n", total_shared_size / (1024.0 * 1024.0));
    
    shm_fd = shm_open("/matrix_opt_shared", O_CREAT | O_RDWR, S_IRUSR | S_IWUSR);
    if (shm_fd == -1) {
        perror("shm_open");
        exit(1);
    }
    
    if (ftruncate(shm_fd, total_shared_size) == -1) {
        perror("ftruncate");
        exit(1);
    }
    
    shared_data = mmap(NULL, total_shared_size, PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (shared_data == MAP_FAILED) {
        perror("mmap");
        exit(1);
    }
    
    shared_data->N = N;
    shared_data->M = M;
    shared_data->completed_processes = 0;
    
    sem_init(&shared_data->mutex_contador, 1, 1);
    
    char *ptr = (char*)shared_data + sizeof(shared_data_t);
    
    shared_data->A = (int**)ptr;
    ptr += N * sizeof(int*);
    shared_data->B = (int**)ptr;
    ptr += M * sizeof(int*);
    shared_data->R = (int**)ptr;
    ptr += N * sizeof(int*);
    
    int *data_A = (int*)ptr;
    ptr += N * M * sizeof(int);
    int *data_B = (int*)ptr;
    ptr += M * N * sizeof(int);
    int *data_R = (int*)ptr;
    
    for (int i = 0; i < N; i++) {
        shared_data->A[i] = data_A + i * M;
        shared_data->R[i] = data_R + i * N;
    }
    for (int i = 0; i < M; i++) {
        shared_data->B[i] = data_B + i * N;
    }
    
    printf("Memoria compartida configurada exitosamente\n");
}

void liberar_memoria_compartida() {
    sem_destroy(&shared_data->mutex_contador);
    
    if (munmap(shared_data, total_shared_size) == -1) {
        perror("munmap");
    }
    
    close(shm_fd);
    shm_unlink("/matrix_opt_shared");
}

void generar_matriz(int **matriz, int filas, int cols) {
    for (int i = 0; i < filas; i++) {
        for (int j = 0; j < cols; j++) {
            matriz[i][j] = (rand() % 5) + 1;
        }
    }
}

void calcular_filas_proceso(int start_row, int end_row, int process_id) {
    printf("Proceso %d procesando filas %d-%d\n", process_id, start_row, end_row-1);
    
    for (int i = start_row; i < end_row; i++) {
        for (int j = 0; j < shared_data->N; j++) {
            shared_data->R[i][j] = 0;
            for (int k = 0; k < shared_data->M; k++) {
                shared_data->R[i][j] += shared_data->A[i][k] * shared_data->B[k][j];
            }
        }
    }
    
    sem_wait(&shared_data->mutex_contador);
    shared_data->completed_processes++;
    printf("Proceso %d completado (%d/%d procesos terminados)\n", 
           process_id, shared_data->completed_processes, MAX_PROCESSES);
    sem_post(&shared_data->mutex_contador);
}

void multiplicar_matrices_fork_mmap_optimizado(int N, int M) {
    pid_t pids[MAX_PROCESSES];
    
    int filas_por_proceso = N / MAX_PROCESSES;
    int filas_extra = N % MAX_PROCESSES;
    int current_row = 0;
    
    printf("Distribución: %d filas por proceso, %d procesos con fila extra\n", 
           filas_por_proceso, filas_extra);
    
    for (int i = 0; i < MAX_PROCESSES; i++) {
        int filas_este_proceso = filas_por_proceso + (i < filas_extra ? 1 : 0);
        int end_row = current_row + filas_este_proceso;
        
        pid_t pid = fork();
        if (pid == 0) {
            calcular_filas_proceso(current_row, end_row, i);
            exit(0);
        } else if (pid > 0) {
            pids[i] = pid;
            current_row = end_row;
        } else {
            perror("fork");
            exit(1);
        }
    }
    
    for (int i = 0; i < MAX_PROCESSES; i++) {
        int status;
        waitpid(pids[i], &status, 0);
    }
    
    printf("Todos los procesos completados\n");
}

double calcular_media(double *tiempos, int n) {
    double suma = 0.0;
    for (int i = 0; i < n; i++) {
        suma += tiempos[i];
    }
    return suma / n;
}

double calcular_desviacion(double *tiempos, int n, double media) {
    double suma = 0.0;
    for (int i = 0; i < n; i++) {
        suma += (tiempos[i] - media) * (tiempos[i] - media);
    }
    return sqrt(suma / n);
}

int main() {
    int N = 1000, M = 1000;
    int ejecuciones = 100;
    double tiempos[ejecuciones];
    
    srand(time(NULL));
    
    printf("=== MULTIPLICACIÓN DE MATRICES CON FORK+MMAP OPTIMIZADO ===\n");
    printf("Tamaño: A[%dx%d] * B[%dx%d] = R[%dx%d]\n", N, M, M, N, N, N);
    printf("Número de procesos: %d\n", MAX_PROCESSES);
    printf("Cores disponibles: %d\n", (int)sysconf(_SC_NPROCESSORS_ONLN));
    printf("Distribución: Cada proceso procesa ~%d filas\n", N/MAX_PROCESSES);
    printf("Ejecutando %d veces...\n\n", ejecuciones);
    
    for (int exec = 0; exec < ejecuciones; exec++) {
        crear_memoria_compartida(N, M);
        
        generar_matriz(shared_data->A, N, M);
        generar_matriz(shared_data->B, M, N);
        
        double inicio = get_time();
        multiplicar_matrices_fork_mmap_optimizado(N, M);
        double fin = get_time();
        
        tiempos[exec] = fin - inicio;
        
        if ((exec + 1) % 10 == 0) {
            printf("Completadas %d ejecuciones... (último: %.3fs)\n", exec + 1, tiempos[exec]);
        }
        
        if (shared_data->completed_processes != MAX_PROCESSES) {
            printf("Advertencia: Solo %d de %d procesos completaron en ejecución %d\n", 
                   shared_data->completed_processes, MAX_PROCESSES, exec + 1);
        }
        
        liberar_memoria_compartida();
    }
    

    double media = calcular_media(tiempos, ejecuciones);
    double desviacion = calcular_desviacion(tiempos, ejecuciones, media);
    
    double min_tiempo = tiempos[0];
    double max_tiempo = tiempos[0];
    for (int i = 1; i < ejecuciones; i++) {
        if (tiempos[i] < min_tiempo) min_tiempo = tiempos[i];
        if (tiempos[i] > max_tiempo) max_tiempo = tiempos[i];
    }
    
    printf("\n=== RESULTADOS FORK+MMAP OPTIMIZADO ===\n");
    printf("Tiempo promedio: %.6f segundos\n", media);
    printf("Desviación estándar: %.6f segundos\n", desviacion);
    printf("Tiempo mínimo: %.6f segundos\n", min_tiempo);
    printf("Tiempo máximo: %.6f segundos\n", max_tiempo);
    
    
    return 0;
}
