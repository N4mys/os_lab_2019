#include <ctype.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <sys/time.h>
#include <sys/types.h>
#include <sys/wait.h>

#include <getopt.h>

#include "find_min_max.h"
#include "utils.h"

int main(int argc, char **argv) {
  int seed = -1;
  int array_size = -1;
  int pnum = -1;
  bool with_files = false;

  while (true) {
    int current_optind = optind ? optind : 1;

    static struct option options[] = {{"seed", required_argument, 0, 0},
                                      {"array_size", required_argument, 0, 0},
                                      {"pnum", required_argument, 0, 0},
                                      {"by_files", no_argument, 0, 'f'},
                                      {0, 0, 0, 0}};

    int option_index = 0;
    int c = getopt_long(argc, argv, "f", options, &option_index);

    if (c == -1) break;

    switch (c) {
      case 0:
        switch (option_index) {
          case 0:
            seed = atoi(optarg);
            if (seed <= 0) { printf("seed must be > 0\n"); return 1; }
            break;
          case 1:
            array_size = atoi(optarg);
            if (array_size <= 0) { printf("array_size must be > 0\n"); return 1; }
            break;
          case 2:
            pnum = atoi(optarg);
            if (pnum <= 0) { printf("pnum must be > 0\n"); return 1; }
            break;
          case 3:
            with_files = true;
            break;

          default:
            printf("Index %d is out of options\n", option_index);
        }
        break;
      case 'f':
        with_files = true;
        break;

      case '?':
        break;

      default:
        printf("getopt returned character code 0%o?\n", c);
    }
  }

  if (optind < argc) {
    printf("Has at least one no option argument\n");
    return 1;
  }

  if (seed == -1 || array_size == -1 || pnum == -1) {
    printf("Usage: %s --seed \"num\" --array_size \"num\" --pnum \"num\" \n",
           argv[0]);
    return 1;
  }

  // Массив для дескрипторов pipe'ов (по 2 на каждый процесс)
  int pipes[pnum][2];

  // Если используем pipe, создаем их ДО fork
  if (!with_files) {
      for (int i = 0; i < pnum; i++) {
          if (pipe(pipes[i]) == -1) {
              perror("pipe");
              return 1;
          }
      }
  }

  int *array = malloc(sizeof(int) * array_size);
  GenerateArray(array, array_size, seed);
  int active_child_processes = 0;

  struct timeval start_time;
  gettimeofday(&start_time, NULL);

  // Размер куска для каждого процесса
  int chunk_size = array_size / pnum;

  for (int i = 0; i < pnum; i++) {
    pid_t child_pid = fork();
    if (child_pid >= 0) {
      // successful fork
      active_child_processes += 1;
      if (child_pid == 0) {
        // ===== ДОЧЕРНИЙ ПРОЦЕСС =====
        
        // Определяем границы для этого процесса
        int begin = i * chunk_size;
        int end = (i == pnum - 1) ? array_size : (i + 1) * chunk_size;

        // Ищем локальные min и max
        struct MinMax local_min_max = GetMinMax(array, begin, end);

        if (with_files) {
          // Записываем результат в файл
          char filename[32];
          sprintf(filename, "tmp_%d.txt", i);
          FILE *f = fopen(filename, "w");
          if (f) {
              fprintf(f, "%d %d", local_min_max.min, local_min_max.max);
              fclose(f);
          }
        } else {
          // Записываем результат в pipe
          close(pipes[i][0]); // Закрываем конец для чтения
          write(pipes[i][1], &local_min_max.min, sizeof(int));
          write(pipes[i][1], &local_min_max.max, sizeof(int));
          close(pipes[i][1]); // Закрываем конец для записи
        }
        return 0; // Ребенок завершается
      }

    } else {
      printf("Fork failed!\n");
      return 1;
    }
  }

  // ===== РОДИТЕЛЬСКИЙ ПРОЦЕСС =====
  
  // Закрываем ненужные концы pipe'ов у родителя
  if (!with_files) {
      for (int i = 0; i < pnum; i++) {
          close(pipes[i][1]); // Родитель не пишет
      }
  }

  while (active_child_processes > 0) {
    wait(NULL);
    active_child_processes -= 1;
  }

  struct MinMax min_max;
  min_max.min = INT_MAX;
  min_max.max = INT_MIN;

  for (int i = 0; i < pnum; i++) {
    int min = INT_MAX;
    int max = INT_MIN;

    if (with_files) {
      // Читаем из файла
      char filename[32];
      sprintf(filename, "tmp_%d.txt", i);
      FILE *f = fopen(filename, "r");
      if (f) {
          fscanf(f, "%d %d", &min, &max);
          fclose(f);
          remove(filename); // Удаляем временный файл
      }
    } else {
      // Читаем из pipe
      read(pipes[i][0], &min, sizeof(int));
      read(pipes[i][0], &max, sizeof(int));
      close(pipes[i][0]);
    }

    if (min < min_max.min) min_max.min = min;
    if (max > min_max.max) min_max.max = max;
  }

  struct timeval finish_time;
  gettimeofday(&finish_time, NULL);

  double elapsed_time = (finish_time.tv_sec - start_time.tv_sec) * 1000.0;
  elapsed_time += (finish_time.tv_usec - start_time.tv_usec) / 1000.0;

  free(array);

  printf("Min: %d\n", min_max.min);
  printf("Max: %d\n", min_max.max);
  printf("Elapsed time: %fms\n", elapsed_time);
  fflush(NULL);
  return 0;
}
