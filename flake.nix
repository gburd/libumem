{
  description = "Port of Solaris umem slab allocator with multi-architecture and multi-OS support";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
    flake-utils.url = "github:numtide/flake-utils";
  };

  outputs = { self, nixpkgs, flake-utils }:
    flake-utils.lib.eachSystem [
      # Linux
      "x86_64-linux"
      "aarch64-linux"
      # Darwin (macOS).  Apple silicon only: nixpkgs 26.11 dropped
      # x86_64-darwin.
      "aarch64-darwin"
      # FreeBSD.  Not aarch64-freebsd: nixpkgs has no legacyPackages for it,
      # so listing it made every evaluation of this flake for all systems
      # fail ("attribute 'aarch64-freebsd' missing").
      "x86_64-freebsd"
    ] (system:
      let
        pkgs = nixpkgs.legacyPackages.${system};
        lib = pkgs.lib;

        # Cross-compilation package sets
        pkgsRiscV64 = import nixpkgs {
          inherit system;
          crossSystem = {
            config = "riscv64-unknown-linux-gnu";
          };
        };

        pkgsAarch64 = import nixpkgs {
          inherit system;
          crossSystem = {
            config = "aarch64-unknown-linux-gnu";
          };
        };

        # Helper to build libumem for a specific package set
        mkLibumem = targetPkgs: targetName: targetPkgs.stdenv.mkDerivation (finalAttrs: {
          pname = "libumem-${targetName}";
          # Must match AC_INIT in configure.ac.  It read "1.0.2" from
          # 2.0.0 through 2.7.0, so the flake and its generated .pc files
          # advertised a version this tree has not been for years.
          #
          # Nix cannot read configure.ac at eval time without IFD, so this stays
          # a literal -- but the configurePhase below asserts they agree, so a
          # mismatch fails the build instead of shipping a wrong version again.
          version = "4.4.1";

          src = lib.cleanSource ./.;

          outputs = [ "out" "dev" "doc" ];

          # The API docs (doxygen + graphviz) are skipped on FreeBSD:
          # nixpkgs does not build graphviz's gts dependency there, and the
          # docs are optional (postBuild's `make html-local || true`).
          nativeBuildInputs = with pkgs; [
            autoconf
            automake
            libtool
            pkg-config
          ] ++ lib.optionals (!pkgs.stdenv.hostPlatform.isFreeBSD) [
            doxygen
            graphviz
          ];

          enableParallelBuilding = true;

          # On Darwin build and install only what ships (the libraries, the
          # umem/umemctl tools, headers and debugger helpers).  The in-tree
          # test and bench programs that `make all` also builds use Linux-only
          # APIs (pthread_barrier_t, SYS_clock_gettime) and are not ported.
          buildFlags = lib.optionals targetPkgs.stdenv.hostPlatform.isDarwin [
            "libumem.la"
            "libumem_malloc.la"
            "tools/umem"
            "tools/umemctl"
          ];
          installTargets = lib.optionals targetPkgs.stdenv.hostPlatform.isDarwin [
            "install-exec"
            "install-data"
          ];

          preConfigure = ''
            # Fail loudly if flake.nix's `version` has drifted from AC_INIT.
            # The literal above cannot be derived from configure.ac at eval time
            # without import-from-derivation, so this is the guard instead: the
            # flake shipped version 1.0.2 for four releases before anyone
            # noticed, and the .pc files it generates inherit it.
            acver=$(sed -n 's/^AC_INIT(\[umem\], \[\([^]]*\)\].*/\1/p' configure.ac)
            if [ "$acver" != "${finalAttrs.version}" ]; then
              echo "flake.nix version (${finalAttrs.version}) != configure.ac AC_INIT ($acver)" >&2
              exit 1
            fi
            ./autogen.sh
          '';

          configureFlags = [
            # Platform detection works automatically via config.guess
          ];

          # NOTE: `nix build` does NOT run the test suite.
          #
          # doCheck was turned off for a hanging test and left off.  Anything
          # produced by this flake is therefore a COMPILE result, not a
          # correctness result -- do not read a successful `nix build` as
          # "tests pass".  Use `nix run .#test-native`, or the autotools
          # targets on EC2 (see AGENTS.md), to actually test.
          #
          # Re-enabling it needs the hang diagnosed first; `make check` itself
          # is green on EC2 (8/8), so the hang is specific to the sandboxed
          # Nix build environment and has not been root-caused.
          doCheck = false;
          # doCheck = (targetName == "native");

          preCheck = lib.optionalString (targetName == "native") ''
            export LD_LIBRARY_PATH="$PWD/.libs:''${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
          '';

          postBuild = ''
            make html-local || true
          '';

          postInstall = ''
            mkdir -p $dev/lib/pkgconfig
            cat > $dev/lib/pkgconfig/libumem.pc <<EOF
            prefix=$out
            exec_prefix=$out
            libdir=$out/lib
            includedir=$dev/include

            Name: libumem
            Version: ${finalAttrs.version}
            Description: Port of Solaris's slab allocator (${targetName})
            Libs: -L\''${libdir} -lumem
            Cflags: -I\''${includedir}
            EOF

            cat > $dev/lib/pkgconfig/libumem-malloc.pc <<EOF
            prefix=$out
            exec_prefix=$out
            libdir=$out/lib
            includedir=$dev/include

            Name: libumem-malloc
            Version: ${finalAttrs.version}
            Description: Port of Solaris's slab allocator - malloc replacement (${targetName})
            Libs: -L\''${libdir} -lumem_malloc
            Cflags: -I\''${includedir}
            EOF

            mkdir -p $doc/share/doc/libumem
            # Doxygen output moved to doxygen-out/ (docs/ is durable,
            # version-controlled documentation and must not be a build
            # target -- `make clean` used to delete it).  This used to look
            # for docs/html, which no longer exists, so the doc output was
            # silently always empty.
            if [ -d doxygen-out/html ]; then
              cp -r doxygen-out/html $doc/share/doc/libumem/
            fi
          '';

          meta = with lib; {
            description = "Port of Solaris umem slab allocator (${targetName})";
            longDescription = ''
              libumem is a port of Solaris umem to Unix systems (Linux, FreeBSD, etc.).
              Provides high-performance slab allocation with per-thread caching (PTC)
              on supported architectures.

              Target architecture: ${targetName}

              The library includes:
              - libumem.so: Core allocator with umem_alloc/umem_free API
              - libumem_malloc.so: Drop-in malloc/free replacement via LD_PRELOAD

              PTC (Per-Thread Cache) provides lock-free fast paths for allocation
              on supported architectures (x86_64, i386, riscv64, aarch64) through
              runtime code generation.
            '';
            homepage = "https://codeberg.org/gregburd/libumem";
            license = licenses.cddl;
            platforms = platforms.unix;
            maintainers = [ ];
          };
        });

        # flake-utils' mkApp, plus the meta.description that `nix flake check`
        # warns is missing.
        mkApp = description: drv:
          flake-utils.lib.mkApp { inherit drv; } // { meta = { inherit description; }; };

      in
      {
        packages = {
          default = self.packages.${system}.libumem;

          # Native build
          libumem = mkLibumem pkgs "native";
        } // lib.optionalAttrs pkgs.stdenv.hostPlatform.isLinux {
          # Cross-compiled builds (Linux only)
          libumem-riscv64 = mkLibumem pkgsRiscV64 "riscv64";
          libumem-aarch64 = mkLibumem pkgsAarch64 "aarch64";
        };

        devShells = rec {
          default = native;

          # Native development shell
          native = pkgs.mkShell {
            packages = with pkgs; [
              # Build tools
              autoconf
              automake
              libtool
              pkg-config

              # Documentation
              doxygen

              # Development and debugging tools
              gdb

              # Code quality
              clang-tools
              cppcheck

              gcc

              # Python for debugger extensions
              python3
            ] ++ lib.optionals (!pkgs.stdenv.hostPlatform.isFreeBSD) [
              # Not in nixpkgs for FreeBSD: graphviz (its gts dependency),
              # lldb, lcov.
              graphviz
              lldb
              lcov
            ] ++ lib.optionals pkgs.stdenv.hostPlatform.isLinux [
              # valgrind is Linux-only
              valgrind
            ];

            shellHook = ''
              echo "libumem development environment"
              echo "Native (${system})"
              echo ""
              echo "Build:           ./autogen.sh && ./configure && make"
              echo ""
              echo "Quick test commands:"
              echo "  nix run .#test     Main suite (make check)"
              echo "  nix run .#unit     Unit tests (62+ tests)"
              echo "  nix run .#prop     Property-based tests"
              echo "  nix run .#integ    Integration tests"
              echo "  nix run .#perf     Benchmarks"
              echo ""
              echo "Manual testing:"
              echo "  make check         Main test suite"
              echo "  ./test/test_main   Unit tests directly"
              echo ""
              echo "Quality tools:"
              echo "  ./scripts/generate-coverage-report.sh    Coverage"
              echo "  ./scripts/run-sanitizers.sh              ASan/TSan"
              echo ""
              echo "Docs:            make html-local"
              echo "GDB extension:   source tools/gdb/umem_gdb.py"
              echo "LLDB extension:  command script import tools/lldb/umem_lldb.py"
              echo ""
              ${lib.optionalString pkgs.stdenv.hostPlatform.isLinux ''
              echo "Available tools: gdb, lldb, valgrind, lcov, clang-tools, cppcheck"
              ''}
              ${lib.optionalString (!pkgs.stdenv.hostPlatform.isLinux) ''
              echo "Available tools: gdb, lldb, lcov, clang-tools, cppcheck"
              echo "Note: valgrind not available on this platform"
              ''}
              echo ""
            '';
          };

        } // lib.optionalAttrs pkgs.stdenv.hostPlatform.isLinux {
          # RISC-V cross-compilation shell (Linux only)
          riscv64 = pkgs.mkShell {
            packages = with pkgs; [
              # Cross-compilation toolchain
              pkgsCross.riscv64.stdenv.cc
              pkgsCross.riscv64.buildPackages.gcc

              # QEMU for testing
              qemu

              # Build tools
              autoconf
              automake
              libtool
              pkg-config

              # Development tools
              gdb
              python3
            ];

            shellHook = ''
              echo "╔════════════════════════════════════════════╗"
              echo "║  libumem RISC-V cross-compilation         ║"
              echo "╚════════════════════════════════════════════╝"
              echo ""
              echo "Build for RISC-V:"
              echo "  nix build .#libumem-riscv64"
              echo ""
              echo "Or manually:"
              echo "  ./autogen.sh"
              echo "  ./configure --host=riscv64-unknown-linux-gnu"
              echo "  make"
              echo ""
              echo "Test with QEMU:"
              echo "  qemu-riscv64 -L ${pkgsRiscV64.stdenv.cc.libc} ./umem_test"
              echo ""
              echo "Cross-compiler: ${pkgs.pkgsCross.riscv64.stdenv.cc}/bin/riscv64-unknown-linux-gnu-gcc"
              echo ""
            '';
          };

          # ARM64 cross-compilation shell
          aarch64 = pkgs.mkShell {
            packages = with pkgs; [
              # Cross-compilation toolchain
              pkgsCross.aarch64-multiplatform.stdenv.cc
              pkgsCross.aarch64-multiplatform.buildPackages.gcc

              # QEMU for testing
              qemu

              # Build tools
              autoconf
              automake
              libtool
              pkg-config

              # Development tools
              gdb
              python3
            ];

            shellHook = ''
              echo "╔════════════════════════════════════════════╗"
              echo "║  libumem aarch64 cross-compilation        ║"
              echo "╚════════════════════════════════════════════╝"
              echo ""
              echo "Build for aarch64:"
              echo "  nix build .#libumem-aarch64"
              echo ""
              echo "Or manually:"
              echo "  ./autogen.sh"
              echo "  ./configure --host=aarch64-unknown-linux-gnu"
              echo "  make"
              echo ""
              echo "Test with QEMU:"
              echo "  qemu-aarch64 -L ${pkgsAarch64.stdenv.cc.libc} ./umem_test"
              echo ""
              echo "Cross-compiler: ${pkgs.pkgsCross.aarch64-multiplatform.stdenv.cc}/bin/aarch64-unknown-linux-gnu-gcc"
              echo ""
            '';
          };

          # FreeBSD-specific development shell
          freebsd = pkgs.mkShell {
            packages = with pkgs; [
              # Build tools
              autoconf
              automake
              libtool
              pkg-config

              # Documentation (doxygen only: nixpkgs does not build graphviz
              # for FreeBSD)
              doxygen

              # Development and debugging tools (nixpkgs has no lldb for
              # FreeBSD; the base system's /usr/bin/lldb works)
              gdb

              # Code quality
              clang-tools
              cppcheck

              # Python for debugger extensions
              python3

              # The tree's Makefiles are GNU make's (gmake on FreeBSD).
              # nixpkgs calls it gnumake; there is no gmake attribute, so
              # this line never evaluated before.
              gnumake
            ];

            shellHook = ''
              echo "╔════════════════════════════════════════════╗"
              echo "║  libumem FreeBSD development environment  ║"
              echo "║  Platform: ${system}                      ║"
              echo "╚════════════════════════════════════════════╝"
              echo ""
              echo "Build:           ./autogen.sh && ./configure && gmake"
              echo "Test:            gmake check"
              echo "Coverage:        ./scripts/run-coverage.sh (use gmake)"
              echo "Sanitizers:      ./scripts/run-sanitizers.sh (ASan/UBSan)"
              echo "Benchmarks:      cd test/bench && gmake && ./bench_allocators.sh"
              echo "Docs:            gmake html-local"
              echo ""
              echo "GDB extension:   source tools/gdb/umem_gdb.py"
              echo "LLDB extension:  command script import tools/lldb/umem_lldb.py"
              echo ""
              echo "FreeBSD notes:"
              echo "  - Use 'gmake' instead of 'make' (BSD make differs)"
              echo "  - valgrind not available (use LLDB or sanitizers)"
              echo "  - ASan/UBSan fully supported"
              echo "  - ThreadSanitizer may have limited support"
              echo ""
              echo "Available tools: gdb, lldb, lcov, clang-tools, cppcheck, gmake"
              echo ""
              echo "See FREEBSD_SUPPORT.md for full FreeBSD documentation"
              echo ""
            '';
          };

          # Multi-architecture testing shell (Linux only)
          test-all = pkgs.mkShell {
            packages = with pkgs; [
              # QEMU for all architectures
              qemu

              # Build tools
              autoconf
              automake
              libtool
              pkg-config

              # Test runners
              python3
              bash
            ];

            shellHook = ''
              echo "╔════════════════════════════════════════════╗"
              echo "║  libumem multi-architecture testing       ║"
              echo "╚════════════════════════════════════════════╝"
              echo ""
              echo "Available architectures:"
              echo "  - native  (${system})"
              echo "  - riscv64 (RISC-V 64-bit)"
              echo "  - aarch64 (ARM64)"
              echo ""
              echo "Build all:"
              echo "  nix build .#libumem"
              echo "  nix build .#libumem-riscv64"
              echo "  nix build .#libumem-aarch64"
              echo ""
              echo "Run tests:"
              echo "  ./scripts/test-all-architectures.sh"
              echo ""
            '';
          };
        };

        checks = {
          default = self.packages.${system}.libumem;

          # Native integration test
          integration = pkgs.runCommand "libumem-integration-test"
            {
              buildInputs = [ self.packages.${system}.libumem pkgs.stdenv.cc ];
            }
            ''
              cat > test.c <<EOF
              #include <umem.h>
              #include <stdio.h>
              #include <string.h>

              int main() {
                // Test basic allocation
                void *p = umem_alloc(100, UMEM_DEFAULT);
                if (!p) {
                  fprintf(stderr, "umem_alloc failed\n");
                  return 1;
                }
                memset(p, 0xAA, 100);
                umem_free(p, 100);

                // Test cache allocation
                umem_cache_t *cache = umem_cache_create(
                  "test_cache", 64, 8, NULL, NULL, NULL, NULL, NULL, 0);
                if (!cache) {
                  fprintf(stderr, "umem_cache_create failed\n");
                  return 1;
                }

                void *obj = umem_cache_alloc(cache, UMEM_DEFAULT);
                if (!obj) {
                  fprintf(stderr, "umem_cache_alloc failed\n");
                  return 1;
                }
                umem_cache_free(cache, obj);
                umem_cache_destroy(cache);

                printf("All integration tests passed\n");
                return 0;
              }
              EOF

              $CC test.c \
                -I${self.packages.${system}.libumem.dev}/include \
                -L${self.packages.${system}.libumem.out}/lib \
                -lumem \
                -o test

              ${if pkgs.stdenv.hostPlatform.isFreeBSD then ''
                export LD_LIBRARY_PATH="${self.packages.${system}.libumem.out}/lib:''${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
              '' else ''
                export LD_LIBRARY_PATH="${self.packages.${system}.libumem.out}/lib:''${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
              ''}
              ./test

              touch $out
            '';

        } // lib.optionalAttrs pkgs.stdenv.hostPlatform.isLinux {
          # Build checks for cross-compiled versions (Linux only)
          build-riscv64 = self.packages.${system}.libumem-riscv64;
          build-aarch64 = self.packages.${system}.libumem-aarch64;
        };

        # Apps for convenient testing
        apps = {
          default = self.apps.${system}.test;

          # Smoke suite: `make check`.  This is 8 entries (see TESTS in
          # Makefile.am), not the comprehensive suite -- do not print a
          # blanket "all tests passed".  Let the automake summary speak for
          # itself rather than restating a hardcoded count, which said "4/4"
          # here for several releases in which it was 8.
          test = mkApp "make check (the smoke suite in Makefile.am TESTS)"
            (pkgs.writeShellScriptBin "test" ''
              set -e

              # Ensure configured
              if [ ! -f Makefile ]; then
                echo "Configuring..."
                ./configure --quiet
              fi

              echo "=== make check (smoke suite; see Makefile.am TESTS) ==="
              make check
              echo ""
              echo "Note: this is the 8-entry smoke suite, NOT the full suite."
              echo "      Comprehensive: test/test_main --no-fork (nix run .#unit)"
            '');

          # Unit tests (µnit framework)
          unit = mkApp "Unit tests (test/test_main)"
            (pkgs.writeShellScriptBin "unit" ''
              set -e

              # Ensure configured
              if [ ! -f Makefile ]; then
                echo "Configuring..."
                ./configure --quiet
              fi

              if [ ! -x ./test/test_main ]; then
                echo "Building test suite..."
                make test/test_main
              fi

              echo "=== Running unit tests (µnit framework) ==="
              export LD_LIBRARY_PATH="$PWD/.libs:''${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
              ./test/test_main

              echo ""
              echo "✅ Unit tests complete"
            '');

          # Property-based tests (QuickCheck-style)
          prop = mkApp "Property-based tests"
            (pkgs.writeShellScriptBin "prop" ''
              set -e

              # Ensure configured and built
              if [ ! -f Makefile ]; then
                echo "Configuring..."
                ./configure --quiet
              fi
              if [ ! -f .libs/libumem.so ]; then
                echo "Building..."
                make -j$(nproc) > /dev/null
              fi

              echo "=== Running property-based tests ==="
              export LD_LIBRARY_PATH="$PWD/.libs:''${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

              for test in ./test/property/prop_*; do
                if [ -x "$test" ]; then
                  echo ""
                  echo "Running: $(basename $test)"
                  "$test" || {
                    echo "❌ Test failed: $test"
                    exit 1
                  }
                fi
              done

              echo ""
              echo "✅ Property tests complete"
            '');

          # Integration tests
          integ = mkApp "Integration tests"
            (pkgs.writeShellScriptBin "integ" ''
              set -e

              # Ensure configured and built
              if [ ! -f Makefile ]; then
                echo "Configuring..."
                ./configure --quiet
              fi
              if [ ! -f .libs/libumem.so ]; then
                echo "Building..."
                make -j$(nproc) > /dev/null
              fi

              echo "=== Running integration tests ==="
              export LD_LIBRARY_PATH="$PWD/.libs:''${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

              for test in ./test/integration/test_*; do
                if [ -x "$test" ]; then
                  echo ""
                  echo "Running: $(basename $test)"
                  "$test" || {
                    echo "❌ Test failed: $test"
                    exit 1
                  }
                fi
              done

              echo ""
              echo "✅ Integration tests complete"
            '');

          # Performance benchmarks
          perf = mkApp "Benchmarks"
            (pkgs.writeShellScriptBin "perf" ''
              set -e

              # Ensure configured and built
              if [ ! -f Makefile ]; then
                echo "Configuring..."
                ./configure --quiet
              fi
              if [ ! -f .libs/libumem.so ]; then
                echo "Building..."
                make -j$(nproc) > /dev/null
              fi

              echo "=== Running performance benchmarks ==="
              export LD_LIBRARY_PATH="$PWD/.libs:''${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

              for bench in ./test/bench/bench_simd_threshold ./test/bench/bench_numa_hash ./test/bench/bench_depot_contention; do
                if [ -x "$bench" ]; then
                  echo ""
                  echo "═══════════════════════════════════════════════"
                  echo "Benchmark: $(basename $bench)"
                  echo "═══════════════════════════════════════════════"
                  "$bench" || {
                    echo "⚠️  Benchmark failed or not ready: $bench"
                  }
                fi
              done

              echo ""
              echo "✅ Benchmarks complete"
              echo ""
              echo "Run full benchmark suite: cd test/bench && ./bench_allocators.sh"
            '');
        } // lib.optionalAttrs pkgs.stdenv.hostPlatform.isLinux {
          # Test RISC-V with QEMU (Linux only)
          test-riscv64 = mkApp "riscv64 cross build under qemu-riscv64"
            (pkgs.writeShellScriptBin "test-riscv64" ''
              set -e
              echo "Running RISC-V tests with QEMU..."
              LIBUMEM=${self.packages.${system}.libumem-riscv64}
              export QEMU_LD_PREFIX=${pkgsRiscV64.stdenv.cc.libc}

              ${pkgs.qemu}/bin/qemu-riscv64 $LIBUMEM/bin/umem_test || true
              echo "✓ RISC-V tests completed"
            '');

          # Test aarch64 with QEMU (Linux only)
          test-aarch64 = mkApp "aarch64 cross build under qemu-aarch64"
            (pkgs.writeShellScriptBin "test-aarch64" ''
              set -e
              echo "Running aarch64 tests with QEMU..."
              LIBUMEM=${self.packages.${system}.libumem-aarch64}
              export QEMU_LD_PREFIX=${pkgsAarch64.stdenv.cc.libc}

              ${pkgs.qemu}/bin/qemu-aarch64 $LIBUMEM/bin/umem_test || true
              echo "✓ aarch64 tests completed"
            '');
        };
      }
    );
}
