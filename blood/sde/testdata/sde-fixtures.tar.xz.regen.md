# `sde-fixtures.tar.xz` — regeneration

This binary is `tar -cJf` of [sde-fixtures/](sde-fixtures/) (the four JSON files; **README.md excluded**). Used by `blood/sde/import_tests.blood` as a realistic but tiny download: the same unpacking runs as in the app, on bytes whose contents the tests know.

The binary is committed because the tests only read xz and never write it.

## When to regenerate

Whenever any file under [sde-fixtures/](sde-fixtures/) changes (a new test row, a renamed field, etc.). Some tests read the JSON folder, others this archive. Both must hold the same rows.

## How to regenerate

From the repo root, with Git Bash (or any shell that ships `tar` with xz support):

```bash
cd blood/sde/testdata
tar -cJf sde-fixtures.tar.xz -C sde-fixtures categories.json groups.json meta.json types.json
```

Verify (should be ~1 KB):

```bash
ls -la sde-fixtures.tar.xz
tar -tJf sde-fixtures.tar.xz
```

Commit the new binary. **Do not** add `sde-fixtures/README.md` to the archive — the import only reads the four required JSON files, and including the README would change the expected entry count in tests that iterate the archive.
