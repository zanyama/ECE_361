# Thanksgiving contest: pie

The guests sit in a singly linked circle.
One malloc per guest, with the name stored inside the node.
A million guests take about 32 MB: each round skips whole laps with (k - 1) % m and frees the guest who leaves.

I optimized for memory and gave up speed for large k on large tables, where walking up to the whole circle per guest gets slow (a counted tree would fix that, at 48 bytes a guest).
