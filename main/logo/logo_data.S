// =============================================================================
// SYNWAVE - main/logo/logo_data.S
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The compressed layers of the logos, as they are, in the program (firmware and screen simulator alike).
    .section .rodata.synwave_logo, "a"
    .balign 4
    .global synwave_logo_data
synwave_logo_data:
    .incbin "logo/logo_assets.z"
#if defined(__linux__)
    .section .note.GNU-stack, "", %progbits
#endif
