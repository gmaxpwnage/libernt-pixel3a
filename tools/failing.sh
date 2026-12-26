#!/bin/bash
# The kept error lines of some tests from a phone log. usage: failing.sh log.txt test[ test...] ; N=lines
L=$1; shift; for t; do echo "== $t"; awk -v t=" $t:" -v m=${N:-14} '/  \| /{b[n++]=$0;next} /^\[[0-9.]+\] (d3d1|d3d11|d3d12|dxgi|d3dk|d3dkmt|d2d1|dwms|dwmstack|open|opengl32|vulk|vulkan-1) /{if(index($0,t)){for(i=n>m?n-m:0;i<n;i++)print b[i]; print; exit} n=0} {n=0}' $L | sed 's/^\[[0-9.]*\] *| //; s/Test failed: //' | cut -c1-${W:-230}; done
