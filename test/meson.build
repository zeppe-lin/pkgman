vercomp_sources = [
  '../src/helpers.cpp',
  '../src/versioncomparator.cpp',
]

vercomp = executable(
  'vercomp',
  vercomp_sources,
  cpp_args: ['-DTEST'],
  install: false
)

test('version comparator', vercomp)

argparser_test = executable(
  'argparser-test',
  [
    'argparser_alias_test.cpp',
    '../src/argparser.cpp',
  ],
  include_directories: include_directories('../src'),
  install: false
)

test('argument parser aliases', argparser_test)

pkgmksetting_test = executable(
  'pkgmksetting-test',
  [
    'pkgmksetting_test.cpp',
    '../src/argparser.cpp',
    '../src/helpers.cpp',
    '../src/pkgmksetting.cpp',
  ],
  include_directories: include_directories('../src'),
  install: false
)

test('alternate pkgmk configuration file', pkgmksetting_test)

pkgdb_root_test = executable(
  'pkgdb-root-test',
  [
    'pkgdb_root_test.cpp',
    '../src/argparser.cpp',
    '../src/pkgdb.cpp',
    '../src/p_regex.cpp',
  ],
  include_directories: [
    include_directories('stubs'),
    include_directories('../src'),
  ],
  install: false
)

test('alternate-root package database', pkgdb_root_test)

# Exercise real libpkgcore locking, not the transaction fixture's stub.
pkgdb_session_test = executable(
  'pkgdb-session-test',
  ['pkgdb_session_test.cpp', '../src/pkgdb.cpp', '../src/p_regex.cpp'],
  include_directories: include_directories('../src'),
  dependencies: libpkgcore_dep,
  install: false,
)

test('package database session lifetime', pkgdb_session_test)

bash = find_program('bash', required: false)
if bash.found()
  test(
    'bash completion',
    bash,
    args: [
      files('completion.sh'),
      meson.project_source_root() / 'completion' / 'pkgman.bash',
    ],
  )
endif

# Exercise the real transaction path with an isolated installed-state fixture.
sysup_test = executable(
  'sysup-test',
  sources + files('sysup_test.cpp'),
  include_directories: [
    include_directories('stubs'),
    include_directories('../src'),
  ],
  install: false
)

test('mixed system update', sysup_test)
