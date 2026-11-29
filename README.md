# CPE-2600 Labs 11-12: Multiprocessing and Multithreading

- **Name:** Ava Latoria
- **Assignment:** Lab 12: Multithreading
- **Section:** CPE-2600 121

This project renders a 50-frame Mandelbrot zoom using multiprocessing and
multithreading. `mandelmovie` maintains a configurable process pool. Each
child is created with `fork()` and then uses `execl()` to run `mandel` for one
frame. Within each child, `mandel` uses a configurable pool of pthread workers
to calculate separate regions of the image concurrently.

## Build and run

The project requires the libjpeg development package. Build both programs
with:

```sh
make
```

Generate the required 50 frames with, for example, five simultaneous child
processes and four threads per child:

```sh
./mandelmovie -p 5 -t 4
```

Frames are named `mandel0.jpg` through `mandel49.jpg`. The `-p` value must be
between 1 and the number of frames, and `-t` supports 1 through 20 threads per
child. Run `./mandelmovie -h` for all options.

Create the movie after all frames are generated:

```sh
ffmpeg -i mandel%d.jpg mandel.mpg
```

## Lab 11 runtime measurements

The program was timed while generating all 50 frames with each of the required
process counts.

| Processes | Runtime (seconds) |
|----------:|------------------:|
| 1         | 124.439           |
| 2         | 40.779            |
| 5         | 17.531            |
| 10        | 10.086            |
| 20        | 7.944             |
| 50        | 8.600             |

![Runtime versus number of processes](runtime_plot.png)

Increasing the number of child processes reduced the total generation time in
every test. The largest improvement occurred from one to two processes, where
runtime fell from 124.439 seconds to 40.779 seconds. Later increases still
helped, but produced diminishing returns: doubling from 10 to 20 processes
reduced runtime by only 2.142 seconds, compared with the much larger gains at
lower process counts. Increasing the pool to 50 processes raised the runtime
slightly to 8.600 seconds. This indicates that process-management overhead and
competition for the available CPU resources eventually outweigh the benefit
of adding more processes.

## Lab 12 multithreading implementation

The image is divided into horizontal regions, one for each requested worker
thread. A structure passes the shared image pointer, Mandelbrot coordinates,
iteration limit, and row boundaries to each pthread. Because the regions do
not overlap, workers can safely write directly to the shared image without a
mutex. The main thread joins every worker before the completed image is saved.
The Lab 11 process pool remains intact, and `mandelmovie` passes its `-t`
setting to every child it starts.

## Combined process and thread runtime measurements

Each entry is the elapsed time in seconds to generate all 50 images with the
specified combination.

| Threads / Processes | 1 | 2 | 5 | 10 | 20 |
|----------------------:|--:|--:|--:|---:|---:|
| 1  | 65.77 | 40.38 | 27.38 | 15.20 | 13.95 |
| 2  | 51.26 | 32.99 | 18.44 | 14.81 | 13.22 |
| 5  | 35.41 | 20.43 | **12.42** | 13.22 | 13.82 |
| 10 | 21.53 | 17.42 | 14.30 | 17.44 | 14.76 |
| 20 | 19.75 | 19.01 | 16.49 | 17.31 | 14.70 |

Multiprocessing had the larger measured effect. With one thread, increasing
from 1 to 20 processes reduced runtime from 65.77 to 13.95 seconds. With one
process, increasing from 1 to 20 threads reduced runtime from 65.77 to 19.75
seconds. The process pool dynamically starts another complete frame whenever
a child finishes, which balances frames that require different amounts of
work. In contrast, each image uses fixed horizontal thread regions and must
wait for its slowest region. Creating and joining a new thread group for every
image also adds overhead.

The measured sweet spot was 5 processes with 5 threads per process, which
completed all 50 images in 12.42 seconds. Larger combinations created more
runnable workers than the CPU could execute simultaneously. Scheduling
overhead, competition for CPU time, and unequal region workloads then offset
the benefit of additional parallelism.
