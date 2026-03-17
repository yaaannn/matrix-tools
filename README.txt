Matrix Tools

Overview
This repository contains a small collection of tools for binary matrix
computation, GF(2^m) to binary-matrix conversion, XOR-network exploration,
and a Dear ImGui desktop workbench that integrates the main functionality.

AI-Generated Code Notice
Important: significant portions of this repository were generated, edited,
or refactored with AI assistance.
The current repository state is not a fully manual, line-by-line human-only
implementation.
If you plan to use this project in research, production, or security-critical
settings, review and validate the code yourself first.

Repository Layout
imgui_gf2
  Dear ImGui desktop application for interactive matrix work.

gf2_matrix
  Core GF(2) matrix implementation in C.

gf2m_matrix
  Conversion helpers for GF(2^m) elements and GF(2^m) matrices.

low-xor
  XOR-count optimization code for binary linear layers.

third_party/imgui
  Vendored Dear ImGui source.

Main Features
Edit and inspect binary matrices in a desktop GUI.
Compute A * B, det(A), branch(A), inv(A), and A^k over GF(2).
Convert one GF(2^m) field element into its binary multiplication matrix.
Expand one GF(2^m) matrix into a block binary matrix.
Run the current low-XOR search flow from the GUI.

Build
The main application is the ImGui workbench in imgui_gf2.

Configure:
cmake -S imgui_gf2 -B build/imgui_gf2

Build:
cmake --build build/imgui_gf2

Run:
./build/imgui_gf2/imgui_gf2

GF(2^m) Conventions
The current GF(2^m) conversion code uses:
- hexadecimal irreducible polynomial input such as 0x13
- hexadecimal field elements such as 0x2
- the polynomial basis
- basis order [1, x, x^2, ..., x^(m-1)]
- the right-companion interpretation for the generator matrix L

Notes
This repository is currently best described as a research or prototype codebase.
The GUI embeds its font at build time.
Some tools are specialized for binary linear layers and do not generalize to
arbitrary finite fields without redesign.
