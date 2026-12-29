#!/bin/bash
# runs a .3dsx in our own copy of Azahar (C:\Users\YOU\kh2_test) and prints its result file. usage: azahar_test.sh APP.3dsx RESULT(under sdmc)
# stops only the Azahar it started
T=/mnt/c/Users/YOU/kh2_test; R=$T/azahar/user/sdmc/$2; cp "$1" $T/app.3dsx; rm -f "$R"; cd $T || exit 1
ID=$(powershell.exe -NoProfile -Command "(Start-Process -PassThru 'C:\Users\YOU\kh2_test\azahar\azahar.exe' -ArgumentList 'C:\Users\YOU\kh2_test\app.3dsx').Id" | tr -d '\r')
for i in $(seq 1 $((${LIMIT:-240} / 2))); do sleep 2; grep -q 'Finished\|NOT VALID\|no memory' "$R" 2>/dev/null && break; done; sleep 1; cat "$R"
powershell.exe -NoProfile -Command "Stop-Process -Id $ID -Force"
