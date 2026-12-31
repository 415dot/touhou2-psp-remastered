# Translate the remaining gameplay assembly by hand

Only about 28% of the gameplay program is decompiled, so the port starts from ReC98 and the rest is translated to C++ by hand, boss by boss. Machine conversion would run sooner but leave code that is hard to debug, and recreating by observation would change patterns and timing. Each translated part is checked against the original running in a PC-98 emulator.
