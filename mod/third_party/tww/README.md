# Vendored from zeldaret/tww

Wind Waker Link's player code (`daPy_lk_c`) from the zeldaret/tww decompilation, commit in
`TWW_COMMIT`. zeldaret/tww is released under CC0 1.0 (public domain dedication).

The first commit of these files is verbatim. Every change after that adapts them to compile inside
`namespace ww` against Dusklight's (Twilight Princess) engine headers; see `git log -p` on this
folder and `mod/src/ww/compat/` for the layer that maps Wind Waker's engine calls to TP's.

`include/LkAnm.h` and `include/Link.h` are tww's generated archive index headers (file names and
indices only, no game data).
