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

| Threads / Processes | 1 | 2 | 5 | 10 | 20 | 50 |
|---------------------:|--:|--:|--:|---:|---:|---:|
| 1  | 101.21 | 37.69 | 16.99 | **8.78** | 11.52 | 14.02 |
| 2  | 56.96 | 27.35 | 11.11 | 9.51 | 10.70 | 10.43 |
| 5  | 30.15 | 14.17 | 9.41 | 10.58 | 10.56 | 10.49 |
| 10 | 17.46 | 11.50 | 10.84 | 10.47 | 10.28 | 10.56 |
| 20 | 13.60 | 11.86 | 11.10 | 11.93 | 11.10 | 10.83 |

Multiprocessing had the larger measured effect. With one thread, increasing
from 1 to 10 processes reduced runtime from 101.21 to 8.78 seconds. With one
process, increasing from 1 to 20 threads reduced runtime from 101.21 to 13.60
seconds. The process pool dynamically starts another complete frame whenever
a child finishes, which balances frames that require different amounts of
work. In contrast, each image uses fixed horizontal thread regions and must
wait for its slowest region. Creating and joining a new thread group for every
image also adds overhead.

The measured sweet spot was 10 processes with 1 thread per process, which
completed all 50 images in 8.78 seconds. Increasing that configuration to 20
or 50 processes made the run slower, and most combinations using many threads
leveled out near 10 to 12 seconds. At that point, scheduling overhead,
competition for CPU time, and unequal region workloads offset the benefit of
additional parallelism.
