# Governance

## 1. Purpose and scope

This document defines the contribution, review, platform support, and release policies for ChuspaPulse.

Its purpose is to establish clear responsibilities, maintain code quality, document supported platforms, and provide a predictable process for integrating changes and publishing releases.

The policies in this document apply to contributors, reviewers, and maintainers.

## 2. Roles and responsibilities

### 2.1 Contributors

Contributors are responsible for:

- Reporting bugs and proposing improvements.

- Following the project's coding conventions and architecture.

- Providing clear descriptions of their changes.

- Adding or updating tests when applicable.

- Updating documentation affected by their changes.

- Ensuring that their contributions do not introduce unnecessary regressions.

Contributors should submit changes through pull requests targeting the `dev` branch.

### 2.2 Reviewers

Reviewers are responsible for:

- Checking code correctness and maintainability.

- Verifying that changes follow the project's architecture and conventions.

- Reviewing test coverage and compatibility.

- Identifying potential regressions and security concerns.

- Requesting changes when acceptance criteria are not met.

### 2.3 Maintainers

Maintainers are responsible for:

- Coordinating project development.

- Reviewing and approving contributions.

- Managing the integration of changes into `dev`.

- Maintaining the platform support policy.

- Coordinating releases and merges into `main`.

- Ensuring that project documentation remains consistent with the actual implementation.

Maintainers may request additional reviews or tests before accepting a contribution.

## 3. Code review policy

All changes should be submitted through pull requests.

The review process follows these guidelines:

1. Contributions should be based on the latest `dev` branch.

2. Pull requests must describe their purpose and reference the related issue when applicable.

3. Changes should be limited to the scope of the proposed contribution.

4. Tests must be added or updated when the change affects existing functionality.

5. Documentation must be updated when public behavior, configuration, or supported platforms change.

6. A maintainer must review and approve a pull request before it is merged.

7. Changes that introduce unresolved regressions or fail required checks must not be merged.

Direct changes to `main` should be avoided. The `main` branch is reserved for stable releases.

## 4. Supported platforms

ChuspaPulse uses the following platform support tiers.

### 4.1 Support tiers

- **Tier 1 – Primary support:** The reference platform. It receives priority for development, testing, bug fixes, and release validation.

- **Tier 2 – Secondary support:** Platforms or architectures with partial, experimental, or best-effort support. Compatibility is evaluated according to available implementations and testing resources.

- **Unsupported:** Platforms without maintained native implementations or validated compatibility.

### 4.2 Platform support matrix

| Operating system / Architecture | Tier | Status | Notes |

|---|---|---|---|

| Linux x86_64 (Kernel 5.4+) | Tier 1 | Supported | Primary development and validation platform. |

| Windows 10/11 x86_64 | Tier 2 | In development | Some native collectors exist, but they are not fully integrated into the main execution flow. |

| ARM64 | Tier 2 | Best effort | Support depends on the operating system, available native implementations, and validation environment. |

| macOS 12+ | Unsupported | Not supported | Native collectors and platform integration are not currently maintained. |

### 4.3 Platform support considerations

Linux x86_64 is the reference environment for development and release validation.

Windows support remains under development. Existing CPU and uptime collectors do not imply that all collectors or the complete execution flow are supported.

ARM64 is classified as Tier 2. Contributions targeting this architecture should provide build and runtime evidence for the specific operating system and environment being supported.

macOS is not currently supported. Contributions intended to add macOS support must include the required native implementations, integration, tests, and documentation before its support status can be reconsidered.

The support matrix must reflect the actual state of the codebase and should be updated whenever platform support changes.

## 5. New collector acceptance criteria

New collectors must follow the existing collector architecture and satisfy the following requirements:

1. **Interface compliance:** Implement the `ICollector` interface, including `nombre()` and `recolectar()`.

2. **Platform compatibility:** Use appropriate native system interfaces and avoid introducing unnecessary platform-specific dependencies into shared code.

3. **Error handling:** Handle unavailable sources, invalid data, and system errors appropriately. Use the project's established error handling mechanisms.

4. **Metric consistency:** Return normalized metrics with stable names, values, and units.

5. **Registration:** Integrate the collector into `SystemMonitor` using `SystemMonitor::addCollector()`.

6. **Build integration:** Register the required source files and dependencies in the appropriate CMake configuration.

7. **Testing:** Include tests for normal operation, invalid data, and unavailable system resources where applicable.

8. **Documentation:** Document the collector's purpose, supported platforms, data sources, and limitations.

9. **Regression prevention:** Verify that the new collector does not break existing collectors or supported platform builds.

Collectors should be tested using the project's build and test procedures, including `ctest` where applicable.

Platform-specific collectors must not be presented as generally supported until their integration and validation are complete.

## 6. Release process

The project follows a development-to-release workflow:

`dev` → `main`

### 6.1 Development phase

- New features, fixes, and documentation changes are integrated into `dev` through pull requests.

- Changes must pass the applicable review and validation requirements.

- Maintainers are responsible for keeping the development branch in a usable state.

### 6.2 Release preparation

Before preparing a release, maintainers should:

1. Review the changes integrated into `dev`.

2. Verify that required tests and build checks pass.

3. Review known bugs and unresolved regressions.

4. Update the changelog and release documentation when applicable.

5. Confirm that the documented platform support matches the validated state of the software.

### 6.3 Stable release

- Stable releases are published from `main`.

- The release candidate is integrated from `dev` into `main` after validation and maintainer approval.

- Releases should use version tags to identify the published source state.

- Release notes should summarize relevant changes, fixes, and known limitations.

After a release, ongoing development continues in `dev`.

## 7. Policy maintenance

This document should be reviewed whenever there are significant changes to:

- Project roles or contribution procedures.

- Platform support and architecture compatibility.

- Collector architecture or acceptance requirements.

- Review and release workflows.

Maintainers are responsible for keeping this policy accurate and consistent with the repository's implementation and documentation.
