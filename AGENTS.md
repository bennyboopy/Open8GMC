# Open8GMC engineering workflow

- Check open GitHub issues and open pull request feedback when starting or resuming work.
- Use open issues as the queue and work in dependency order. Record blockers and
  PR links on the relevant issue.
- Run `make clean` and `make test` before submitting changes. Include test commands
  and results in the PR, and update documentation when behavior or evidence changes.
- Keep verified evidence distinct from hypotheses. Document the provenance and
  license of external inputs before adding them.
- Keep v0.01 host-only with actuator outputs disabled by default. Leave target
  memory, register mappings, and startup code unresolved until verified.
- Exclude proprietary OEM firmware, EEPROM dumps, VINs, and credentials.
