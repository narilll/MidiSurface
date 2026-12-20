#!/usr/bin/env ruby
# tests/ci/mutate.rb <repo-root> <case> | --list       (T-007)
# Red cases for tools/check_workflows.rb: each case damages a copy of the real ci.yml in one way and
# the checker must reject it with the message of that case. The copies live in a temp directory.
require 'tmpdir'
require 'open3'

# case => [expected message regex, lambda(ci.yml text) => { file name => text }]
def sub(text, from, to)
  raise "case out of date: #{from.inspect} not found" unless text.include?(from)
  text.sub(from) { to }
end

CASES = {
  'bad_preset' => [/configure preset 'core-linux-clang' does not exist/,
    ->(t) { { 'ci.yml' => sub(t, 'cmake --preset core-linux-gcc', 'cmake --preset core-linux-clang') } }],
  'job_missing' => [/required job 'Tools'/,
    ->(t) { { 'ci.yml' => sub(t, 'name: Tools', 'name: Toolz') } }],
  'path_missing' => [/path 'tools\/nope.sh' does not exist/,
    ->(t) { { 'ci.yml' => sub(t, "      - run: |\n          tmp=", "      - run: tools/nope.sh\n      - run: |\n          tmp=") } }],
  'job_without_preset' => [/job 'macOS TSan' does not configure with preset 'macos-tsan'/,
    ->(t) { { 'ci.yml' => sub(t, 'cmake --preset macos-tsan -D', 'cmake --preset macos-asan -D') } }],
  'no_ctest' => [/job 'macOS ASan\/UBSan' does not run ctest/,
    ->(t) { { 'ci.yml' => sub(t, "      - run: ctest --preset macos-asan --schedule-random\n", '') } }],
  'ctest_in_comment' => [/job 'Linux GCC' does not run ctest/,
    ->(t) { { 'ci.yml' => sub(t, '- run: ctest --preset core-linux-gcc --schedule-random',
                               "- run: |\n          # ctest --preset core-linux-gcc --schedule-random\n          echo skipped") } }],
  'or_true' => [/command ignores failure/,
    ->(t) { { 'ci.yml' => sub(t, 'ctest --preset macos-tsan --schedule-random', 'ctest --preset macos-tsan --schedule-random || true') } }],
  'if_false' => [/job 'Windows MSVC' has 'if'/,
    ->(t) { { 'ci.yml' => sub(t, "    runs-on: windows-latest\n", "    runs-on: windows-latest\n    if: false\n") } }],
  'continue_on_error' => [/continue-on-error/,
    ->(t) { { 'ci.yml' => sub(t, "    name: macOS TSan\n", "    name: macOS TSan\n    continue-on-error: true\n") } }],
  'format_without_test' => [/job 'Format' does not run: ctest/,
    ->(t) { { 'ci.yml' => sub(t, " --no-tests=error\n", "\n") } }],
  'schema_echo' => [/job 'Schema check' does not run the command/,
    ->(t) { { 'ci.yml' => sub(t, 'npx --yes ajv-cli@5.0.0', 'echo ok ajv-cli') } }],
  'no_seed' => [/job 'macOS full': configure lacks -DMS_TEST_SEED=/,
    ->(t) { { 'ci.yml' => sub(t, 'cmake --preset macos-debug -DMS_TEST_SEED=${{ github.run_number }}', 'cmake --preset macos-debug') } }],
  'no_schedule_random' => [/job 'macOS coverage': ctest lacks --schedule-random/,
    ->(t) { { 'ci.yml' => sub(t, 'ctest --preset macos-coverage --schedule-random', 'ctest --preset macos-coverage') } }],
  'ctest_no_match' => [/job 'macOS ASan\/UBSan': command lines differ/,
    ->(t) { { 'ci.yml' => sub(t, 'ctest --preset macos-asan --schedule-random', "ctest --preset macos-asan --schedule-random -R '^nomatch$'") } }],
  'ctest_excluded' => [/job 'macOS ASan\/UBSan': command lines differ/,
    ->(t) { { 'ci.yml' => sub(t, 'ctest --preset macos-asan --schedule-random', 'ctest --preset macos-asan --schedule-random -E .') } }],
  'or_exit_0' => [/job 'macOS TSan': command lines differ/,
    ->(t) { { 'ci.yml' => sub(t, 'ctest --preset macos-tsan --schedule-random', 'ctest --preset macos-tsan --schedule-random || exit 0') } }],
  'semicolon_true' => [/job 'macOS TSan': command lines differ/,
    ->(t) { { 'ci.yml' => sub(t, 'ctest --preset macos-tsan --schedule-random', 'ctest --preset macos-tsan --schedule-random; true') } }],
  'exit_before_ctest' => [/job 'Linux GCC': command lines differ/,
    ->(t) { { 'ci.yml' => sub(t, '- run: ctest --preset core-linux-gcc --schedule-random',
                               "- run: |\n          exit 0\n          ctest --preset core-linux-gcc --schedule-random") } }],
  'trigger_filter' => [/trigger 'push' has filters/,
    ->(t) { { 'ci.yml' => sub(t, "on:\n  push:\n  pull_request:\n", "on:\n  push:\n    branches: [never]\n") } }],
  'needs_skipped_job' => [/job 'macOS full' has 'needs'/,
    ->(t) { { 'ci.yml' => sub(sub(t, "    name: macOS full\n", "    name: macOS full\n    needs: gate\n"),
                              "\njobs:\n", "\njobs:\n  gate:\n    if: false\n    runs-on: ubuntu-latest\n    steps:\n      - run: echo gate\n") } }],
  'shell_true' => [/step with shell 'true \{0\}'/,
    ->(t) { { 'ci.yml' => sub(t, '- run: ctest --preset core-linux-gcc --schedule-random',
                               "- shell: 'true {0}'\n        run: ctest --preset core-linux-gcc --schedule-random") } }],
  'build_dry_run' => [/job 'macOS TSan': command lines differ/,
    ->(t) { { 'ci.yml' => sub(t, 'cmake --build --preset macos-tsan', 'cmake --build --preset macos-tsan -- -n') } }],
  'seed_unset' => [/job 'macOS ASan\/UBSan': command lines differ/,
    ->(t) { { 'ci.yml' => sub(t, 'cmake --preset macos-asan -DMS_TEST_SEED=${{ github.run_number }}', 'cmake --preset macos-asan -DMS_TEST_SEED=${{ github.run_number }} -UMS_TEST_SEED') } }],
  'job_in_manual_workflow' => [/required job 'Linux GCC'/,
    ->(t) {
      a, rest = t.split("  linux-gcc:\n", 2)
      job, b = rest.split("  windows-msvc:\n", 2)
      head = t[/\A.*?^jobs:\n/m]
      { 'ci.yml' => a + "  windows-msvc:\n" + b,
        'manual.yml' => head.sub(/^on:.*?^permissions/m, "on:\n  workflow_dispatch:\n\npermissions") + "  linux-gcc:\n" + job }
    }]
}.freeze

if ARGV[0] == '--list'
  puts CASES.keys
  exit 0
end
root, name = ARGV
expect, mutate = CASES.fetch(name) { abort "unknown case #{name}" }
real = File.read(File.join(root, '.github/workflows/ci.yml'))
Dir.mktmpdir do |d|
  mutate.call(real).each { |f, text| File.write(File.join(d, f), text) }
  out, st = Open3.capture2e('ruby', ENV['CHECKER'] || File.join(root, 'tools/check_workflows.rb'), root, d)
  puts out
  abort "case #{name}: checker accepted the damaged workflow" if st.success?
  abort "case #{name}: rejected for another reason than #{expect.inspect}" unless out =~ expect
end
