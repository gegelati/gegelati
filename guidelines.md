# GEGELATI: what remains to do

Only what is left to do is listed here. Remove an item once it is done.

**The main rule: the library is made for humans, so the code must always be easy to read and to use.**

The items come from reading the code in December 2026. Paths are relative to `gegelatilib/`, unless they start with `test/`.

## 1. Next in line

- [ ] **Crossover:** add it to the reproduction.
- [ ] **Code generation:** add the C code generation again, for the new library.

## 2. Before the release

### Make the code simpler
- [ ] Delete `include/old`, `src/old` and the more than 40 disabled test files (keep them in a git branch if needed).
- [ ] Remove code generation until it is written again: it only adds `#ifdef CODE_GENERATION` to the instructions. Update the CI too.
- [ ] Replace `AddPrimitiveType` and `MultByConstant` with `LambdaInstruction`.

### Features
- [ ] **Standard instructions:** sub, mult, protected div, cos, exp, ln, min, max...
- [ ] **Novelty search:** rewrite it. It is hard to read, and slow because it copies nested maps at each step.
- [ ] **Final test:** evaluate the best individual on test data. `PredictionProblem` can have testing data, but no step evaluates on it.
- [ ] **Modular Hierarchical Steps:** make TPG step in a "hierarchicalStep" or something similar, for the aggregation of members at least.
- [ ] **Continue an evolution from a file.** The importer reads a population, but:
  - `evolve` creates a new population instead of using it;
  - `ExportStep` does not save the introns;
  - the state of the random generator, the archive and the protected vertices are not saved;
  - only scalars of type `size_t`, `int`, `double`, `float`, and individuals, can be saved.
- [ ] Warn when an environment cannot be copied: the evaluation then uses a single thread without saying it.

### MNIST app
- [ ] Update it to the current library. It still uses `Module::add`, `LogStep`, `logColumns` and the old `NoveltySearchAssigner`, so it cannot compile.

### Tests
- [ ] Write files in a temporary folder: the tests modify `test/dat/graph.dot` and `graphBest.dot`, which are in git.
- [ ] Check behaviours rather than random numbers in `test/evolutionAlgorithmTest.cpp` and `test/_archiveTPGTest.cpp`.
- [ ] More determinist tests with golden values are required.

### Documentation
- [ ] Update `tuto.md`. It still describes `initialize`, `add` and `LogStep`, and says that modules own no data.
- [ ] Rewrite `README.md` with a short complete example, and describe the new library in `Changelog.md`.
- [ ] Add the licence header to the files that do not have it (136 of 158).
- [ ] Fix the outdated comments, such as the "original source layout" of `DataValue`.

## 3. After the release

- [ ] **Representations:** CGP, TGP, ATPG and MAPLE. Separate the representation from its interpreter.
- [ ] **LGP registers:** accept any type of registers, not only `double`, without a list of the possible types in the code.
- [ ] **Operators:** more mutators and more selectors (MAP-Elites, CVT-MAP-Elites, classification).
- [ ] **Novelty search:** archive kept between generations, and selection mixing fitness and novelty.
- [ ] **Tools:** policy and execution statistics, Python bindings.
- [ ] **Speed:** find why the debug build is so slow, and avoid evaluating the whole population again at each generation.
- [ ] **Cache of outputs:** execute only once per sample the members and teams shared by several graphs of a TPG. It must be added without changing
      the existing classes, such as `Individual`, and recognise a sample by its content rather than its memory address.
- [ ] **IDs:** compute the ID of an individual from its genotype and representation, to find duplicates.
- [ ] **Build and tutorials:** static library, package managers, and new online tutorials.
