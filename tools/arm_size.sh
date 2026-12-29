#!/bin/bash
# usage: arm_size.sh OBJDIR   ARM code size: game functions, plus helpers shared between units counted once
N=~/devkitpro/devkitARM/bin/arm-none-eabi-nm
$N -S --defined-only "$1"/*.o | awk -v d="$1" 'NF==4{s=strtonum("0x"$2); if($3=="t"||$3=="T"){g+=s; c++} else if(($3=="W"||$3=="V")&&!($4 in w)){w[$4]=1; ws+=s}} END{printf "%s: game functions %.2f MB (%d), shared helpers %.2f MB, total %.2f MB\n", d, g/1048576, c, ws/1048576, (g+ws)/1048576}'
