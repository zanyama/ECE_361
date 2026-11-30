# Thanksgiving contest: pie

I aimed for balance: for k <= 16 the guests sit in a singly linked circle (one malloc per guest, the name stored in the node, about 33 MB for a million guests), and for larger k they are read straight into a balanced tree where each node counts the guests still seated in its left subtree, so a guest is found in about 20 steps, and four removals walk down the tree at once so their cache misses overlap (about 48 MB, under 0.65 s at any k).
The switch is at k = 16 because that is where time x memory crosses over on 1,000,000 guests; for large k I gave up the circle's 15 MB saving, and I measured hand-written buffered input and left it out because it saved too little to be worth the code.
