# A sample extension (docs/EXTENSIONS.md): make EXTENSION=test/extension nhl94 builds build/nhl94-extended with it. It adds one
# Game page row that sets a rule of its own in a free rule slot, and nothing else: the build's checks that the interface links
# and that the game plays on unchanged with the rule at its default.
EXT_HOST := sample.c
EXT_OUT  := native/ext_none.c
