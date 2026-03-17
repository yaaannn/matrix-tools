imgui_gf2

Overview
This is the main desktop application of the repository.
It uses Dear ImGui and integrates the GF(2) and GF(2^m) functionality into a
single interactive workbench.

Build
Configure:
cmake -S imgui_gf2 -B build/imgui_gf2

Build:
cmake --build build/imgui_gf2

Run:
./build/imgui_gf2/imgui_gf2

Current Features
Edit Matrix A, Matrix B, and inspect Result R.
Compute A * B over GF(2).
Compute det(A), branch(A), inv(A), and A^k.
Convert one GF(2^m) field element into its binary multiplication matrix.
Expand one GF(2^m) matrix into a binary block matrix.
Run the current low-XOR search flow.
Import and export matrices as text.

Notes
The GUI embeds its font at build time.
The project currently targets local desktop usage and experimentation.
