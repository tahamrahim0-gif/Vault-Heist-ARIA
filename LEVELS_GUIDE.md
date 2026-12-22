# How to add a level

Levels are data files. No code change is needed unless you invent a new level *type*.

1. Create a JSON file in `levels/`, e.g. `levels/a2_l6.json`.
2. Add its file name on a new line in `levels/index.txt`. Levels appear on the campaign map in the order listed.
3. Run the game. (Check the file for a missing comma or quote if it does not show up: a file that cannot be read is skipped.)

## Fields

```json
{
  "act": 2,
  "level": 6,
  "title": "Short name shown on the map",
  "type": "bst_search",
  "seed": 26,
  "n": 12,
  "brief": "Text shown in the level briefing and instruction panel.",
  "hint": "Text shown when the player presses H.",
  "outro": "Optional cutscene text shown on the result screen."
}
```

| Field | Meaning | Default |
|---|---|---|
| `act` | 1 to 4, picks the map row | 1 |
| `level` | Number inside the act | 1 |
| `title`, `brief`, `hint`, `outro` | Text. `outro` is optional | empty |
| `type` | One of the types below | required |
| `seed` | Random seed. Same seed = same level every time (reproducible and gradable) | 1 |
| `n` | Tree size or array size | 9 |
| `rounds` | How many times the puzzle repeats inside the level | 1 |
| `k` | Used by `avl_kth`: the starting k (the level asks for the k-th and the (k+2)-th most valuable) | 3 |

Optimal steps and alarm capacity are computed by the model from the generated level, so they never need to be written in the file.

## Level types

| `type` | Concept | Notes |
|---|---|---|
| `traversal` | preorder / inorder / postorder / level-order | Click rooms in patrol order. `n` = 6 to 15 |
| `reconstruct` | build from preorder+inorder, postorder+inorder | Distinct values are generated automatically |
| `height` | heights, then diameter | |
| `lca` | lowest common ancestor and path length | |
| `mirror` | tree inversion | |
| `bst_search`, `bst_insert`, `bst_delete`, `bst_range` | BST operations | |
| `bst_boss` | degenerate chain (keys inserted in sorted order) | `outro` is shown after it |
| `avl_badges` | balance factors | |
| `avl_single`, `avl_double` | manual LL/RR and LR/RL repair | Each rotation type appears at least twice across the act |
| `avl_predict` | predict the rotation before each insert | |
| `avl_kth` | subtree sizes, k-th, rank | |
| `heap_build`, `heap_repair`, `heap_extract`, `heap_race`, `heap_final` | Max Heap and Heap Sort | `n` = array size; inputs are random, reverse-sorted, already-heap or duplicate-heavy depending on the round |

## Example: a harder search level

`levels/a2_l6.json`
```json
{
  "act": 2,
  "level": 6,
  "title": "Deep search",
  "type": "bst_search",
  "seed": 77,
  "n": 20,
  "brief": "A big vault. Find the gold room with as few comparisons as you can.",
  "hint": "Smaller keys go left, larger keys go right."
}
```
Add `a2_l6.json` to `levels/index.txt` and it shows up in Act 2.
