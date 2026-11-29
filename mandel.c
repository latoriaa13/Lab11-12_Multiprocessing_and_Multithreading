/**********************************************
*  Filename: mandel.c
*  Description: creates Mandelbrot JPEG images using pthreads
*  Author: Ava Latoria
*  Date: 11/19/26
**********************************************/

#include <errno.h>
#include <getopt.h>
#include <limits.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "jpegrw.h"

#define DEFAULT_THREADS 1
#define MAX_THREADS 20

/* All information a worker needs to calculate its assigned image rows. */
typedef struct {
    imgRawImage *img;
    double xmin;
    double xmax;
    double ymin;
    double ymax;
    int max_iterations;
    int start_row;
    int end_row;
} ThreadWork;

static int iteration_to_color(int iterations, int max_iterations);
static int iterations_at_point(double x, double y, int max_iterations);
static void *compute_region(void *argument);
static int compute_image(imgRawImage *img, double xmin, double xmax,
                         double ymin, double ymax, int max_iterations,
                         int thread_count);
static int parse_positive_int(const char *text, const char *option_name);
static int parse_thread_count(const char *text);
static void show_help(const char *program);

int main(int argc, char *argv[])
{
    const char *outfile = "mandel.jpg";
    double xcenter = 0.0;
    double ycenter = 0.0;
    double xscale = 4.0;
    double yscale;
    int image_width = 1000;
    int image_height = 1000;
    int max_iterations = 1000;
    int thread_count = DEFAULT_THREADS;
    int option;

    while ((option = getopt(argc, argv, "x:y:s:W:H:m:o:t:h")) != -1) {
        switch (option) {
        case 'x':
            xcenter = atof(optarg);
            break;
        case 'y':
            ycenter = atof(optarg);
            break;
        case 's':
            xscale = atof(optarg);
            break;
        case 'W':
            image_width = parse_positive_int(optarg, "-W");
            break;
        case 'H':
            image_height = parse_positive_int(optarg, "-H");
            break;
        case 'm':
            max_iterations = parse_positive_int(optarg, "-m");
            break;
        case 'o':
            outfile = optarg;
            break;
        case 't':
            thread_count = parse_thread_count(optarg);
            break;
        case 'h':
            show_help(argv[0]);
            return EXIT_SUCCESS;
        default:
            show_help(argv[0]);
            return EXIT_FAILURE;
        }
    }

    if (optind != argc) {
        fprintf(stderr, "mandel: unexpected argument: %s\n", argv[optind]);
        return EXIT_FAILURE;
    }

    yscale = xscale / image_width * image_height;

    printf("mandel: x=%lf y=%lf xscale=%lf yscale=%lf max=%d threads=%d outfile=%s\n",
           xcenter, ycenter, xscale, yscale, max_iterations, thread_count,
           outfile);

    imgRawImage *img = initRawImage(image_width, image_height);
    setImageCOLOR(img, 0);

    if (compute_image(img, xcenter - xscale / 2, xcenter + xscale / 2,
                      ycenter - yscale / 2, ycenter + yscale / 2,
                      max_iterations, thread_count) != 0) {
        freeRawImage(img);
        return EXIT_FAILURE;
    }

    if (storeJpegImageFile(img, outfile) != 0) {
        fprintf(stderr, "mandel: could not write %s\n", outfile);
        freeRawImage(img);
        return EXIT_FAILURE;
    }

    freeRawImage(img);
    return EXIT_SUCCESS;
}

/* Return the number of iterations at a point, up to the configured maximum. */
static int iterations_at_point(double x, double y, int max_iterations)
{
    const double x0 = x;
    const double y0 = y;
    int iterations = 0;

    while (x * x + y * y <= 4 && iterations < max_iterations) {
        const double next_x = x * x - y * y + x0;
        const double next_y = 2 * x * y + y0;
        x = next_x;
        y = next_y;
        ++iterations;
    }

    return iterations;
}

/* Calculate only the rows assigned to one worker thread. */
static void *compute_region(void *argument)
{
    ThreadWork *work = argument;
    const int width = work->img->width;
    const int height = work->img->height;
    const double x_step = (work->xmax - work->xmin) / width;
    const double y_step = (work->ymax - work->ymin) / height;

    for (int row = work->start_row; row < work->end_row; ++row) {
        const double y = work->ymin + row * y_step;
        for (int column = 0; column < width; ++column) {
            const double x = work->xmin + column * x_step;
            const int iterations = iterations_at_point(
                x, y, work->max_iterations);
            setPixelCOLOR(work->img, column, row,
                          iteration_to_color(iterations,
                                             work->max_iterations));
        }
    }

    return NULL;
}

/* Split the image into horizontal regions and calculate them concurrently. */
static int compute_image(imgRawImage *img, double xmin, double xmax,
                         double ymin, double ymax, int max_iterations,
                         int thread_count)
{
    pthread_t threads[MAX_THREADS];
    ThreadWork work[MAX_THREADS];
    int created = 0;
    int failed = 0;

    for (int index = 0; index < thread_count; ++index) {
        work[index].img = img;
        work[index].xmin = xmin;
        work[index].xmax = xmax;
        work[index].ymin = ymin;
        work[index].ymax = ymax;
        work[index].max_iterations = max_iterations;
        work[index].start_row = index * (int)img->height / thread_count;
        work[index].end_row = (index + 1) * (int)img->height / thread_count;

        const int result = pthread_create(&threads[index], NULL,
                                          compute_region, &work[index]);
        if (result != 0) {
            fprintf(stderr, "mandel: pthread_create failed: %s\n",
                    strerror(result));
            failed = 1;
            break;
        }
        ++created;
    }

    /* Every successfully created worker must finish before its data is used. */
    for (int index = 0; index < created; ++index) {
        const int result = pthread_join(threads[index], NULL);
        if (result != 0) {
            fprintf(stderr, "mandel: pthread_join failed: %s\n",
                    strerror(result));
            failed = 1;
        }
    }

    return failed ? -1 : 0;
}

static int iteration_to_color(int iterations, int max_iterations)
{
    return (int)(0xFFFFFF * iterations / (double)max_iterations);
}

/* Parse an integer option without silently accepting malformed input. */
static int parse_positive_int(const char *text, const char *option_name)
{
    char *end;

    errno = 0;
    const long value = strtol(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' || value < 1 ||
        value > INT_MAX) {
        fprintf(stderr, "mandel: %s requires a positive integer\n",
                option_name);
        exit(EXIT_FAILURE);
    }

    return (int)value;
}

/* Parse and enforce the Lab 12 requirement of one through twenty threads. */
static int parse_thread_count(const char *text)
{
    char *end;

    errno = 0;
    const long value = strtol(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' || value < 1 ||
        value > MAX_THREADS || value > INT_MAX) {
        fprintf(stderr, "mandel: -t requires an integer from 1 to %d\n",
                MAX_THREADS);
        exit(EXIT_FAILURE);
    }

    return (int)value;
}

static void show_help(const char *program)
{
    printf("Usage: %s [options]\n", program);
    printf("Options:\n");
    printf("  -m <max>      Maximum iterations per point (default: 1000)\n");
    printf("  -x <coord>    X coordinate of image center (default: 0)\n");
    printf("  -y <coord>    Y coordinate of image center (default: 0)\n");
    printf("  -s <scale>    Image scale on the X-axis (default: 4)\n");
    printf("  -W <pixels>   Image width (default: 1000)\n");
    printf("  -H <pixels>   Image height (default: 1000)\n");
    printf("  -o <file>     Output file (default: mandel.jpg)\n");
    printf("  -t <threads>  Worker threads, 1-%d (default: %d)\n",
           MAX_THREADS, DEFAULT_THREADS);
    printf("  -h             Show this help text\n");
}
