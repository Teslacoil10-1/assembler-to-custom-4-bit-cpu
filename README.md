# Assembler

a custom assembler i made for my own 4 bit cpu that i also made in digital logic simulator

# Tech stack

- C++ 23
- Xmake

# Build

- clone the repo
- install xmake
- update your compiler to c++ 23
- build ```xmake```
- use ```./assembler-to-custom-4-bit-cpu/build/linux/x86_64/release/assembler ./assembly_file_name.asm```

# Examples

## Input file
```
LOAD 12
SUB 1
OUT
SUB 1
HALT
```
## Output
```
001C
0031
0040
0031
0050
```
