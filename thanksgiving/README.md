# Thanksgiving contest: pie

The guests sit in a singly linked circle with one malloc per guest and the name stored inside the node, so a million guests only take about 32 MB, and each round skips the whole laps with (k - 1) % m and frees the guest who leaves.
I optimized for memory and gave up speed for large k on large tables, where walking up to the whole circle per guest gets slow (a counted tree would fix that, at 48 bytes a guest).
