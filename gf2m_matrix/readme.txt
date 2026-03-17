gf2m_matrix

Overview
This module converts GF(2^m) data into binary matrices under the polynomial
basis.

Current Capabilities
Convert one GF(2^m) field element into its binary multiplication matrix.
Expand one GF(2^m) matrix into a block binary matrix by replacing each field
entry with its corresponding binary block.

Input Conventions
The irreducible polynomial is provided in hexadecimal form, for example 0x13.
Field elements are provided in hexadecimal form, for example 0x2.
Field matrix entries are hexadecimal values separated by spaces, commas,
or semicolons.
Spaces and underscores in the hexadecimal input are ignored.

Basis and Matrix Convention
Polynomial basis.
Basis order: [1, x, x^2, ..., x^(m-1)].
Right-companion interpretation for the generator matrix L.

Important Note
This module validates the shape of the polynomial input, but it assumes the
polynomial provided by the user is already irreducible.
