
### 16-bit CPU Emulator (crumb)

A simple 16-bit CPU emulator with its own assembler and build system, built to explore low-level programming and CPU architecture.

Project Structure

.
├── Makefile
├── crumb
├── main.S
├── bin/
├── src/
├── include/
└── vasm/

Build

All you need is GCC, Make, and Bash.

To assemble and build an assembly program, simply run:

./crumb main.S

You can also pass any other ".S" file:

./crumb path/to/program.S

The "crumb" script handles the entire build process automatically.

Components

- "src/" – CPU emulator source code.
- "include/" – Header files and shared definitions.
- "vasm/" – Assembler and related files.
- "bin/" – Build outputs and binaries.
- "main.S" – Example assembly program.
- "crumb" – Automated build script.
- "Makefile" – Build automation.

Requirements

- GCC
- GNU Make
- Bash

Have fun experimenting with 16-bit assembly.