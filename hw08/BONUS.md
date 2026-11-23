# Bonus: bst_remove

`int bst_remove(bst_t *t, int key)` in bst.c removes the first copy of
`key` a search reaches and frees exactly one node. It returns 0, or -1
if `t` is NULL or `key` is not in the tree (then nothing changes).

It searches with `struct node **link`, a pointer to the pointer that
points at the current node: `&t->root` at the start, then the parent's
`leftChild` or `rightChild`. Writing `*link = ...` unhooks the node
from whoever pointed at it, so removing the root is not a special case.

The three cases:

- **no children (a leaf):** `*link = NULL`, free the node.
- **one child:** `*link` = that child, so the child moves up into the
  node's spot. Free the node.
- **two children:** find the smallest key of the right subtree (go
  right once, then left until there is no left child). Copy that key
  into the node, then remove the smallest key's node instead. It has no
  left child, so it is always one of the two cases above.

Run it with `make bonus`, which builds and runs tests/test_remove.c
with the sanitizers.

## The original's seven keys: 27 14 35 10 19 31 42

            27
          /    \
        14      35
       /  \    /  \
     10   19  31   42

## Remove 10: no children (a leaf)

14's leftChild becomes NULL.

            27
          /    \
        14      35
          \    /  \
          19  31   42

## Remove 14: one child

14's only child is 19, so 27's leftChild now points at 19.

            27
          /    \
        19      35
               /  \
              31   42

## Remove 27: two children

The smallest key in 27's right subtree is 31 (go to 35, then left to
31, which has no left child). 31 is copied into the root, and 31's old
node, a leaf, is removed (35's leftChild becomes NULL).

            31
          /    \
        19      35
                  \
                   42
