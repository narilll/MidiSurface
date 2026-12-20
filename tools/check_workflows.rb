#!/usr/bin/env ruby
# tools/check_workflows.rb <repo-root> <workflow-dir>      (ARCHITECTURE.md §15.7, TESTING.md §12)
# Local check of the CI workflow files, for a machine that cannot run them:
#   - every file parses as YAML and every job has steps;
#   - every preset named by "cmake --preset", "cmake --build --preset" and "ctest --preset" exists in
#     CMakePresets.json (in the configure, build and test list respectively);
#   - every path under tools/, tests/ or docs/ that a step names exists;
#   - the jobs of §15.7 are present, each with its preset.
# Exits 1 and prints one line per problem.
require 'yaml'
require 'json'

root, dir = ARGV
abort 'usage: check_workflows.rb <repo-root> <workflow-dir>' unless root && dir

# job name => preset its steps must name (nil: no preset)
REQUIRED = {
  'macOS full' => 'macos-debug', 'macOS ASan/UBSan' => 'macos-asan', 'macOS TSan' => 'macos-tsan',
  'macOS coverage' => 'macos-coverage', 'iOS simulator' => 'ios-sim', 'Linux GCC' => 'core-linux-gcc',
  'Windows MSVC' => 'core-windows-msvc', 'Format' => nil, 'Schema check' => nil,
  'Tools' => 'macos-release'
}.freeze

presets = JSON.parse(File.read(File.join(root, 'CMakePresets.json')))
known = {
  'configure' => presets['configurePresets'], 'build' => presets['buildPresets'],
  'test' => presets['testPresets']
}.transform_values { |l| l.map { |p| p['name'] } }

problems = []
seen = {}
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
  jobs.each do |id, job|
    name = job['name'] || id
    steps = job['steps']
    unless steps.is_a?(Array) && !steps.empty?
      problems << "#{file}: job '#{name}' has no steps"
      next
    end
    used = []
    steps.each do |s|
      run = s['run'].to_s
      run.scan(/(ctest|cmake --build|cmake)\s+--preset\s+([\w-]+)/) do |cmd, p|
        kind = { 'ctest' => 'test', 'cmake --build' => 'build', 'cmake' => 'configure' }[cmd]
        used << p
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
    end
    seen[name] = used.uniq
  end
end

REQUIRED.each do |name, preset|
  if !seen.key?(name)
    problems << "required job '#{name}' (ARCHITECTURE.md §15.7) is missing"
  elsif preset && !seen[name].include?(preset)
    problems << "job '#{name}' does not use preset '#{preset}'"
  end
end

if problems.empty?
  puts "check_workflows: #{files.size} file(s), #{seen.size} jobs, all of §15.7 present"
else
  problems.each { |p| puts "check_workflows: #{p}" }
  exit 1
end
