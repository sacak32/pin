#!/bin/bash

#/home/bocalan2/parsec-benchmark/ext/splash2x/apps/barnes/inst/amd64-linux.gcc-pthreads/bin/barnes 16 < /home/bocalan2/parsec-benchmark/ext/splash2x/apps/barnes/run/input_16 > a.out &
#/home/bocalan2/parsec-benchmark/ext/splash2x/apps/raytrace/inst/amd64-linux.gcc-pthreads/bin/raytrace -s -p16 -a2 /home/bocalan2/parsec-benchmark/ext/splash2x/apps/raytrace/run/balls4.env > a.out &
#/home/bocalan2/parsec-benchmark/ext/splash2x/apps/ocean_cp/inst/amd64-linux.gcc-pthreads/bin/ocean_cp -n1026 -p16 -e1e-07 -r20000 -t28800 > a.out &
#/home/bocalan2/parsec-benchmark/ext/splash2x/apps/ocean_ncp/inst/amd64-linux.gcc-pthreads/bin/ocean_ncp -n1026 -p16 -e1e-07 -r20000 -t28800 > a.out &
#/home/bocalan2/parsec-benchmark/ext/splash2x/apps/radiosity/inst/amd64-linux.gcc-pthreads/bin/radiosity -bf 1.5e-2 -batch -room -p 16 > a.out &
#/home/bocalan2/parsec-benchmark/ext/splash2x/apps/water_spatial/inst/amd64-linux.gcc-pthreads/bin/water_spatial 16 < /home/bocalan2/parsec-benchmark/ext/splash2x/apps/water_spatial/run/input_16 > a.out &
#/home/bocalan2/parsec-benchmark/ext/splash2x/apps/water_nsquared/inst/amd64-linux.gcc-pthreads/bin/water_nsquared 64 < /root/parsec-benchmark/ext/splash2x/apps/water_nsquared/run/input_64 > a.out &

#/home/bocalan2/parsec-benchmark/ext/splash2x/kernels/cholesky/inst/amd64-linux.gcc-pthreads/bin/cholesky -p64 < /home/bocalan2/parsec-benchmark/ext/splash2x/kernels/cholesky/run/tk29.O > a.out &
#/home/bocalan2/parsec-benchmark/ext/splash2x/kernels/fft/inst/amd64-linux.gcc-pthreads/bin/fft -m24 -p64 > a.out &
#/home/bocalan2/parsec-benchmark/ext/splash2x/kernels/lu_cb/inst/amd64-linux.gcc-pthreads/bin/lu_cb -p64 -n2048 -b16 > a.out &
#/home/bocalan2/parsec-benchmark/ext/splash2x/kernels/lu_ncb/inst/amd64-linux.gcc-pthreads/bin/lu_ncb -p64 -n2048 -b16 > a.out &
#/home/bocalan2/parsec-benchmark/ext/splash2x/kernels/radix/inst/amd64-linux.gcc-pthreads/bin/radix -p64 -r4096 -n67108864 -m2147483647 > a.out & 

#/home/bocalan2/parsec-benchmark/pkgs/apps/blackscholes/inst/amd64-linux.gcc-pthreads/bin/blackscholes 64 /root/parsec-benchmark/pkgs/apps/blackscholes/run/in_16K.txt /root/parsec-benchmark/pkgs/apps/blackscholes/run/prices.txt > a.out &
#/home/bocalan2/parsec-benchmark/pkgs/apps/fluidanimate/inst/amd64-linux.gcc-pthreads/bin/fluidanimate 16 5 /home/bocalan2/parsec-benchmark/pkgs/apps/fluidanimate/run/in_100K.fluid /home/bocalan2/parsec-benchmark/pkgs/apps/fluidanimate/run/out.fluid > a.out &
#/home/bocalan2/parsec-benchmark/pkgs/apps/bodytrack/inst/amd64-linux.gcc-pthreads/bin/bodytrack /home/bocalan2/parsec-benchmark/pkgs/apps/bodytrack/run/sequenceB_4 4 4 4000 5 0 16 > a.out &
#/home/bocalan2/parsec-benchmark/pkgs/apps/ferret/inst/amd64-linux.gcc-pthreads/bin/ferret /root/parsec-benchmark/pkgs/apps/ferret/run/corel lsh /root/parsec-benchmark/pkgs/apps/ferret/run/queries 10 20 64 /root/parsec-benchmark/pkgs/apps/ferret/run/output.txt > a.out &
#cd /home/bocalan2/parsec-benchmark/pkgs/apps/facesim/run && /home/bocalan2/parsec-benchmark/pkgs/apps/facesim/inst/amd64-linux.gcc-pthreads/bin/facesim -timing -threads 16 > /home/bocalan2/pin/source/tools/MyPinTool/a.out &

/home/bocalan2/parsec-benchmark/pkgs/kernels/streamcluster/inst/amd64-linux.gcc-pthreads/bin/streamcluster 10 20 32 4096 4096 1000 none output.txt 16 > a.out &
#/home/bocalan2/parsec-benchmark/pkgs/kernels/dedup/inst/amd64-linux.gcc-pthreads/bin/dedup -c -p -v -t 16 -i /home/bocalan2/parsec-benchmark/pkgs/kernels/dedup/run/media.dat -o /home/bocalan2/parsec-benchmark/pkgs/kernels/dedup/run/output.dat.ddp > a.out &
#/home/bocalan2/parsec-benchmark/pkgs/kernels/canneal/inst/amd64-linux.gcc-pthreads/bin/canneal 16 15000 2000 /home/bocalan2/parsec-benchmark/pkgs/kernels/canneal/run/400000.nets 128 > a.out &

echo "The PID of the command is $!"
sleep 10
# numastat -p $!
#cat /proc/$!/stat
../../../pin -pid $! -t obj-intel64/mypinatrace.so
#../../../pin -pid $! -t obj-intel64/count.so
#../../../pin -pid $! -t obj-intel64/test.so
#parsecmgmt -a run -p splash2x.barnes -n 32 -i simlarge
