#!/usr/bin/env ruby
# tools/check_workflows.rb <repo-root> <workflow-dir>      (ARCHITECTURE.md §15.7, TESTING.md §12)
# Local check of the CI workflow files, for a machine that cannot run them. Only files triggered by
# push or pull_request count. It checks that
#   - every file parses as YAML and every job has steps;
#   - every preset named by "cmake --preset", "cmake --build --preset" and "ctest --preset" exists
#     in CMakePresets.json (configure, build and test list respectively) and every path under
#     tools/, tests/ or docs/ that a step names exists (shell comment lines are ignored);
#   - each job of §15.7 is present and runs configure, build and, where the preset has a test
#     preset, ctest with that preset, with the seed (-DMS_TEST_SEED=...) and --schedule-random;
#   - the Format job runs "ctest -R '^format_check$' --no-tests=error", the Schema check job runs
#     the exact command of TESTING.md §11.3;
#   - the command lines of each required job equal the expected list exactly (one list below);
#   - required jobs have no needs, no non-default shell (but the MSVC environment step) and the
#     push/pull_request triggers carry no filters;
#   - no required job or step can pass while failing: no "|| true", continue-on-error or "if"
#     (fast track: job-level continue-on-error: true is allowed on the INFORMATIONAL jobs)
#     (except "if: always()" on a step).
# Exits 1 and prints one line per problem.
require 'yaml'
require 'json'

root, dir = ARGV
abort 'usage: check_workflows.rb <repo-root> <workflow-dir>' unless root && dir

# job name => preset its steps must run (nil: none)
REQUIRED = {
  'macOS full' => 'macos-debug', 'macOS ASan/UBSan' => 'macos-asan', 'macOS TSan' => 'macos-tsan',
  'macOS coverage' => 'macos-coverage', 'iOS simulator' => 'ios-sim', 'Linux GCC' => 'core-linux-gcc',
  'Windows MSVC' => 'core-windows-msvc', 'Format' => 'macos-debug', 'Schema check' => nil,
  'Tools' => 'macos-release'
}.freeze
AJV = 'npx --yes ajv-cli@5.0.0 validate --spec=draft2020 -s docs/schema/project.schema.json -d "$tmp/*.json"'
SEED = '-DMS_TEST_SEED=${{ github.run_number }}'
BREW = 'brew install llvm@22 cmake ninja'
# Fast track (docs/FAST_TRACK.md): these jobs are informational and may carry continue-on-error: true.
INFORMATIONAL = ['Linux GCC', 'Windows MSVC', 'macOS coverage'].freeze
def full(p)
  [BREW, "cmake --preset #{p} #{SEED}", "cmake --build --preset #{p}", "ctest --preset #{p} --schedule-random"]
end
EXPECTED = {
  'macOS full' => full('macos-debug').tap { |l| l[1] += ' -DMS_CLANG_TIDY=OFF' }, 'macOS ASan/UBSan' => full('macos-asan'),
  'macOS TSan' => full('macos-tsan'), 'macOS coverage' => full('macos-coverage'),
  'iOS simulator' => [BREW, 'cmake --preset ios-sim', 'cmake --build --preset ios-sim -- -sdk iphonesimulator'],
  'Linux GCC' => full('core-linux-gcc')[1..-1], 'Windows MSVC' => full('core-windows-msvc')[1..-1],
  'Format' => [BREW, "cmake --preset macos-debug #{SEED}",
               "ctest --preset macos-debug -R '^format_check$' --no-tests=error"],
  'Schema check' => ['tmp=$(mktemp -d)',
                     'for f in docs/examples/*.midisurface; do cp "$f" "$tmp/$(basename "$f" .midisurface).json"; done',
                     'npx --yes ajv-cli@5.0.0 validate --spec=draft2020 -s docs/schema/project.schema.json -d "$tmp/*.json"'],
  'Tools' => [BREW, 'cmake --preset macos-release', 'cmake --build --preset macos-release']
}.freeze
MSVC_STEP = 'Load MSVC environment' # the one step that may set a shell; its lines are not compared
FORMAT_CMD = "ctest --preset macos-debug -R '^format_check$' --no-tests=error"

presets = JSON.parse(File.read(File.join(root, 'CMakePresets.json')))
known = {
  'configure' => presets['configurePresets'], 'build' => presets['buildPresets'],
  'test' => presets['testPresets']
}.transform_values { |l| l.map { |p| p['name'] } }

problems = []
seen = {} # job name => [run text]
lines = {} # job name => command lines (comments, blank lines and the MSVC step left out)
files = Dir.glob(File.join(dir, '*.{yml,yaml}')).sort
problems << "#{dir}: no workflow files" if files.empty?
files.each do |file|
  begin
    doc = YAML.safe_load(File.read(file))
  rescue StandardError => e
    problems << "#{file}: not valid YAML: #{e.message}"
    next
  end
  jobs = doc.is_a?(Hash) ? doc['jobs'] : nil
  unless jobs.is_a?(Hash) && !jobs.empty?
    problems << "#{file}: no jobs"
    next
  end
  on = doc.key?('on') ? doc['on'] : doc[true] # Ruby 2.6 reads the key "on" as true
  triggers = on.is_a?(Hash) ? on.keys : Array(on)
  next unless (triggers & %w[push pull_request]).any? # other files are not the merge check

  if on.is_a?(Hash)
    %w[push pull_request].each do |t|
      f = on[t]
      problems << "#{file}: trigger '#{t}' has filters (#{f.keys.join(', ')})" if f.is_a?(Hash) && !f.empty?
    end
  end
  jobs.each do |id, job|
    name = job['name'] || id
    steps = job['steps']
    unless steps.is_a?(Array) && !steps.empty?
      problems << "#{file}: job '#{name}' has no steps"
      next
    end
    if REQUIRED.key?(name)
      problems << "job '#{name}' has 'if'" if job.key?('if')
      if job.key?('continue-on-error') && !(INFORMATIONAL.include?(name) && job['continue-on-error'] == true)
        problems << "job '#{name}' has continue-on-error"
      end
      problems << "job '#{name}' has 'needs'" if job.key?('needs')
    end
    runs = steps.map do |s|
      run = s['run'].to_s.lines.reject { |l| l =~ /^\s*#/ }.join
      if REQUIRED.key?(name)
        problems << "job '#{name}': step with continue-on-error" if s.key?('continue-on-error')
        if s.key?('shell') && s['name'] != MSVC_STEP
          problems << "job '#{name}': step with shell '#{s['shell']}'"
        end
        if s.key?('if') && s['if'].to_s.strip != 'always()'
          problems << "job '#{name}': step with 'if: #{s['if']}'"
        end
        problems << "job '#{name}': a command ignores failure (|| true)" if run =~ /\|\|\s*(true|:)/
      end
      run.scan(/(ctest|cmake --build|cmake)\s+--preset\s+([\w-]+)/) do |cmd, p|
        kind = { 'ctest' => 'test', 'cmake --build' => 'build', 'cmake' => 'configure' }[cmd]
        unless known[kind].include?(p)
          problems << "#{file}: job '#{name}': #{kind} preset '#{p}' does not exist in CMakePresets.json"
        end
      end
      run.scan(%r{\b((?:tools|tests|docs)/[\w./*-]+)}) do |(path)|
        next if path.include?('*')
        unless File.exist?(File.join(root, path))
          problems << "#{file}: job '#{name}': path '#{path}' does not exist"
        end
      end
      run
    end
    (lines[name] ||= []).concat(steps.reject { |st| st['name'] == MSVC_STEP }.flat_map do |st|
      st['run'].to_s.lines.map(&:strip).reject { |l| l.empty? || l.start_with?('#') }
    end)
    (seen[name] ||= []) << runs.join("\n")
  end
end

REQUIRED.each do |name, preset|
  unless seen.key?(name)
    problems << "required job '#{name}' (ARCHITECTURE.md §15.7) is missing"
    next
  end
  text = seen[name].join("\n")
  if preset
    q = Regexp.escape(preset)
    tested = known['test'].include?(preset)
    unless text =~ /^\s*cmake\s+--preset\s+#{q}\b/
      problems << "job '#{name}' does not configure with preset '#{preset}'"
    end
    unless name == 'Format' || text =~ /^\s*cmake\s+--build\s+--preset\s+#{q}\b/ # Format only configures
      problems << "job '#{name}' does not build with preset '#{preset}'"
    end
    if tested && name != 'Format'
      unless text =~ /^\s*ctest\s+--preset\s+#{q}\b/
        problems << "job '#{name}' does not run ctest with preset '#{preset}'"
      end
    end
    if tested
      problems << "job '#{name}': configure lacks -DMS_TEST_SEED= (TESTING.md §12)" unless text =~ /^\s*cmake\s+--preset\s+#{q}\b.*-DMS_TEST_SEED=\S/
      if name != 'Format' && text !~ /^\s*ctest\s+--preset\s+#{q}\b.*--schedule-random/
        problems << "job '#{name}': ctest lacks --schedule-random (TESTING.md §12)"
      end
    end
  end
  if lines[name] != EXPECTED[name]
    problems << "job '#{name}': command lines differ from the expected ones\n    expected: #{EXPECTED[name].inspect}\n    found:    #{lines[name].inspect}"
  end
  if name == 'Format'
    problems << "job 'Format' does not run: #{FORMAT_CMD}" unless text.include?(FORMAT_CMD)
  end
  if name == 'Schema check' && !text.include?(AJV)
    problems << "job 'Schema check' does not run the command of TESTING.md §11.3 (ajv-cli@5.0.0)"
  end
end

if problems.empty?
  puts "check_workflows: #{files.size} file(s), #{seen.size} jobs, all of §15.7 present"
else
  problems.each { |p| puts "check_workflows: #{p}" }
  exit 1
end
