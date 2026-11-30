# Thanksgiving contest: pie

I aimed for speed.
For k <= 12 the guests sit in a singly linked circle.
For larger k they sit in a balanced tree where each node counts the guests still seated on its left, so any guest is found in about 20 steps, whatever k is.
The tree walks four guests down at once, so their waits for memory overlap.
Both modes read and write through their own 64 KB buffers instead of fgets and printf.
The switch is at k = 12, where both take the same time, and on 1,000,000 guests the program uses 0.10 to 0.44 s of CPU for every k I measured.
What I gave up is memory: above k = 12 the tree needs about 48 MB, where the circle needs 33 MB.
