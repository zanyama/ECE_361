# Thanksgiving contest: pie

I aimed for balance: for k <= 50 the guests sit in a singly linked circle (one malloc per guest, the name stored in the node, about 33 MB for a million guests), and for larger k they are read straight into a balanced tree where each node counts the guests still seated below it, so each guest is found in about 20 steps instead of walking the circle (about 48 MB, about 1.1 s at any k).
The switch is at k = 50 because that is where time x memory crosses over on 1,000,000 guests; I also measured 64 KB buffered I/O and it did not help, so I left it out.
