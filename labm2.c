#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <sys/time.h>
#include <pthread.h>
#include <math.h>
#include <unistd.h>

#define MAX_THREADS 8 

typedef struct {
    int **A;
    int **B;
    int **R;
    int start_row;
    int end_row;
    int N, M;
    int thread_id;
} thread_data_t;

void* calcular_filas(void* arg) {
    thread_data_t* data = (thread_data_t*)arg;
    
    printf("Hilo %d procesando filas %d-%d\n", data->thread_id, data->start_row, data->end_row-1);
    
    for (int i = data->start_row; i < data->end_row; i++) {
        for (int j = 0; j < data->N; j++) {
            data->R[i][j] = 0;
            for (int k = 0; k < data->M; k++) {
                data->R[i][j] += data->A[i][k] * data->B[k][j];
            }
        }
    }
    
    printf("Hilo %d completado\n", data->thread_id);
    return NULL;
}

double get_time() {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec + tv.tv_usec / 1000000.0;
}

void generar_matriz(int **matriz, int filas, int cols) {
    for (int i = 0; i < filas; i++) {
        for (int j = 0; j < cols; j++) {
            matriz[i][j] = (rand() % 5) + 1;
        }
    }
}

int** crear_matriz(int filas, int cols) {
    int **matriz = (int**)malloc(filas * sizeof(int*));
    for (int i = 0; i < filas; i++) {
        matriz[i] = (int*)malloc(cols * sizeof(int));
    }
    return matriz;
}

void liberar_matriz(int **matriz, int filas) {
    for (int i = 0; i < filas; i++) {
        free(matriz[i]);
    }
    free(matriz);
}

void multiplicar_matrices_pthreads_optimizado(int **A, int **B, int **R, int N, int M) {
    pthread_t threads[MAX_THREADS];
    thread_data_t thread_data[MAX_THREADS];
    
    int filas_por_hilo = N / MAX_THREADS;
    int filas_extra = N % MAX_THREADS;
    
    printf("Distribución: %d filas por hilo, %d hilos con fila extra\n", filas_por_hilo, filas_extra);
    
    int current_row = 0;
    
    for (int i = 0; i < MAX_THREADS; i++) {
        thread_data[i].A = A;
        thread_data[i].B = B;
        thread_data[i].R = R;
        thread_data[i].N = N;
        thread_data[i].M = M;
        thread_data[i].thread_id = i;
        thread_data[i].start_row = current_row;
        
        int filas_este_hilo = filas_por_hilo + (i < filas_extra ? 1 : 0);
        thread_data[i].end_row = current_row + filas_este_hilo;
        
        current_row = thread_data[i].end_row;
        
        pthread_create(&threads[i], NULL, calcular_filas, (void*)&thread_data[i]);
    }
    
    for (int i = 0; i < MAX_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }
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
    
    printf("=== MULTIPLICACIÓN DE MATRICES CON PTHREADS OPTIMIZADO ===\n");
    printf("Tamaño: A[%dx%d] * B[%dx%d] = R[%dx%d]\n", N, M, M, N, N, N);
    printf("Número de hilos: %d\n", MAX_THREADS);
    printf("Cores disponibles: %d\n", (int)sysconf(_SC_NPROCESSORS_ONLN));
    printf("Distribución: Cada hilo procesa ~%d filas\n", N/MAX_THREADS);
    printf("Ejecutando %d veces...\n\n", ejecuciones);
    
    for (int exec = 0; exec < ejecuciones; exec++) {
        int **A = crear_matriz(N, M);
        int **B = crear_matriz(M, N);
        int **R = crear_matriz(N, N);
        
        generar_matriz(A, N, M);
        generar_matriz(B, M, N);
        
        double inicio = get_time();
        multiplicar_matrices_pthreads_optimizado(A, B, R, N, M);
        double fin = get_time();
        
        tiempos[exec] = fin - inicio;
        
        if ((exec + 1) % 10 == 0) {
            printf("Completadas %d ejecuciones... (último: %.3fs)\n", exec + 1, tiempos[exec]);
        }
        
        liberar_matriz(A, N);
        liberar_matriz(B, M);
        liberar_matriz(R, N);
    }
    
    double media = calcular_media(tiempos, ejecuciones);
    double desviacion = calcular_desviacion(tiempos, ejecuciones, media);
    
    double min_tiempo = tiempos[0];
    double max_tiempo = tiempos[0];
    for (int i = 1; i < ejecuciones; i++) {
        if (tiempos[i] < min_tiempo) min_tiempo = tiempos[i];
        if (tiempos[i] > max_tiempo) max_tiempo = tiempos[i];
    }
    
    printf("\n=== RESULTADOS PTHREADS OPTIMIZADO ===\n");
    printf("Tiempo promedio: %.6f segundos\n", media);
    printf("Desviación estándar: %.6f segundos\n", desviacion);
    printf("Tiempo mínimo: %.6f segundos\n", min_tiempo);
    printf("Tiempo máximo: %.6f segundos\n", max_tiempo);
    
    return 0;
}
