"""Hand-written replacements for single guest instructions, by game (gen.py applies them while lifting).

Every game's main is generated at the same address (0x7000000000: they never run at the same time), so the tables
here are per module build id, and setup() picks the one of the module being generated. Each entry maps an address to a
function (gen, address) -> C statement that runs in place of that instruction. Any change here changes GAMELIB_ID
(Makefile): every player's game code is rebuilt after updating.
"""
from lifter import emit_asm_batch as _emit_asm_batch

PATCHES = {}   # (the module's: filled by setup)
VARIANTS = {}  # address -> (mod, instruction): a built-in mod's instruction while its setting is on (runtime rt_mod)
LIGHT_BUILD = set()  # functions the optimizer takes minutes over: compiled without its IR passes
LIGHT_MARK = '// gamebuild: light (tools/patches.py LIGHT_BUILD)\n'


def own(gen, a):
    """The instruction's own code, as gen.py would emit it (for a patch that adds something around it)."""
    li = gen.lift(a)
    return _emit_asm_batch([li.asm]) if li.kind == 'asm' else li.code


# Pikmin 1 v1.1.0 (main)
PIKMIN1_110 = '3a8e744d8f65cdea'
# Pikmin 2 v1.1.0 (main)
PIKMIN2_110 = '9a257fab83444214'


def before(call):
    """Runs `call` (a runtime function taking the Cpu) before the instruction."""
    return lambda gen, a: f'{{ extern void {call}(Cpu *); {call}(c); }} ' + own(gen, a)


# Hagi's assertion reporter (file or expression, ..., a printf format and its arguments), at its first instruction: what
# it's given goes in the log (runtime/hle/game.c rt_hagi_assert). The same code in both games.
GAMES = {
    PIKMIN1_110: dict(patches={0x70001ba120: before('rt_hagi_assert')}, variants={}, light=set()),
    PIKMIN2_110: dict(patches={0x70002a6ae0: before('rt_hagi_assert')}, variants={}, light=set()),
}


def setup(gen):
    """Called by gen.py with each module before it's lifted."""
    g = GAMES.get(gen.nso.build_id[:16])
    if not g:
        return  # (an SDK module)
    PATCHES.update(g['patches'])
    VARIANTS.update(g['variants'])
    LIGHT_BUILD.update(g['light'])
