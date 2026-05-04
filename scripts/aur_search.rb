#!/usr/bin/env ruby
# aur_search.rb â ApmCC+ Ruby AUR Search Helper
# Author: Francesco12o  License: MIT
#
# Usage: ruby aur_search.rb <query> [--json]
# Searches the AUR RPC endpoint and prints formatted results.
# Called by the C layer when the --ruby-search flag is set, or standalone.

require 'net/http'
require 'uri'
require 'json'
require 'optparse'

AUR_RPC = 'https://aur.archlinux.org/rpc/'
VERSION = 'ApmCC+ Letsmake Version-0120.0.09.1-SDK-18+'

# ââ ANSI colours ââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ
module Color
  RESET   = "\e[0m"
  BOLD    = "\e[1m"
  DIM     = "\e[2m"
  RED     = "\e[1;91m"
  GREEN   = "\e[1;92m"
  YELLOW  = "\e[1;93m"
  BLUE    = "\e[1;94m"
  CYAN    = "\e[1;96m"
  WHITE   = "\e[1;97m"

  def self.enabled?
    $stdout.isatty
  end

  def self.c(code, text)
    enabled? ? "#{code}#{text}#{RESET}" : text
  end
end

# ââ HTTP helper âââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ
def aur_rpc(type:, arg:)
  uri = URI(AUR_RPC)
  uri.query = URI.encode_www_form(v: 5, type: type, arg: arg)
  response = Net::HTTP.get_response(uri)
  raise "HTTP #{response.code}" unless response.is_a?(Net::HTTPSuccess)
  JSON.parse(response.body)
rescue => e
  warn Color.c(Color::RED, "[ERR] AUR request failed: #{e.message}")
  nil
end

# ââ Levenshtein distance ââââââââââââââââââââââââââââââââââââââââââââââââââââââ
def levenshtein(a, b)
  a = a.downcase; b = b.downcase
  return b.length if a.empty?
  return a.length if b.empty?
  dp = Array.new(a.length + 1) { |i| Array.new(b.length + 1, 0) }
  (0..a.length).each { |i| dp[i][0] = i }
  (0..b.length).each { |j| dp[0][j] = j }
  (1..a.length).each do |i|
    (1..b.length).each do |j|
      cost = a[i-1] == b[j-1] ? 0 : 1
      dp[i][j] = [dp[i-1][j]+1, dp[i][j-1]+1, dp[i-1][j-1]+cost].min
    end
  end
  dp[a.length][b.length]
end

def best_match(query, names)
  scored = names.map { |n| [n, levenshtein(query, n)] }
  best = scored.min_by { |_, d| d }
  best && best[1] <= 5 ? best[0] : nil
end

# ââ Formatting ââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ
SEP = Color.enabled? ? "\e[2m" + 'â' * 56 + Color::RESET : 'â' * 56

def print_pkg(pkg, idx)
  name    = Color.c(Color::WHITE + Color::BOLD, pkg['Name'])
  ver     = Color.c(Color::GREEN, pkg['Version'])
  votes   = pkg['NumVotes'] || 0
  pop     = format('%.2f', pkg['Popularity'] || 0)
  desc    = pkg['Description'] || ''
  ood     = pkg['OutOfDate']&.> (0) ? Color.c(Color::RED, ' [OUT OF DATE]') : ''

  puts "  #{Color.c(Color::BOLD, "[#{idx}]")} #{name}  #{ver}  " \
       "#{Color.c(Color::DIM, "(#{votes} votes, #{pop} pop)")}#{ood}"
  puts "       #{Color.c(Color::DIM, desc)}" unless desc.empty?
end

def print_pkg_full(pkg)
  puts SEP
  puts "  #{Color.c(Color::BOLD, 'Name')}        : #{Color.c(Color::WHITE, pkg['Name'])}"
  puts "  #{Color.c(Color::BOLD, 'Version')}     : #{Color.c(Color::GREEN, pkg['Version'])}"
  puts "  Description : #{pkg['Description']}"
  puts "  URL         : #{pkg['URL']}"
  puts "  Maintainer  : #{pkg['Maintainer']}"
  puts "  Votes       : #{pkg['NumVotes']}"
  puts "  Popularity  : #{format('%.4f', pkg['Popularity'] || 0)}"
  if (pkg['OutOfDate'] || 0) > 0
    puts "  Out-of-date : #{Color.c(Color::RED, 'YES')}"
  end
  deps = pkg['Depends'] || []
  puts "  Depends     : #{deps.join('  ')}" unless deps.empty?
  mkdeps = pkg['MakeDepends'] || []
  puts "  MakeDepends : #{mkdeps.join('  ')}" unless mkdeps.empty?
  puts SEP
end

# ââ CLI option parsing ââââââââââââââââââââââââââââââââââââââââââââââââââââââââ
options = { json: false, info: false, full: false }
OptionParser.new do |opts|
  opts.banner = "Usage: aur_search.rb <query> [options]"
  opts.on('--json',  'Output raw JSON')           { options[:json]  = true }
  opts.on('--info',  'Show full info for package') { options[:info]  = true }
  opts.on('--full',  'Show full package details')  { options[:full]  = true }
  opts.on('-V', 'Show version')                    { puts VERSION; exit 0 }
  opts.on('-h', '--help', 'Show help')             { puts opts; exit 0 }
end.parse!

query = ARGV.join(' ').strip
if query.empty?
  warn "No query provided. Usage: aur_search.rb <package>"
  exit 1
end

# ââ Info mode âââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ
if options[:info]
  data = aur_rpc(type: 'info', arg: query)
  exit 1 unless data
  if options[:json]
    puts JSON.pretty_generate(data)
    exit 0
  end
  results = data['results'] || []
  if results.empty?
    warn Color.c(Color::RED, "E: No package found for '#{query}'")
    exit 2
  end
  print_pkg_full(results.first)
  exit 0
end

# ââ Search mode âââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ
data = aur_rpc(type: 'search', arg: query)
exit 1 unless data

if options[:json]
  puts JSON.pretty_generate(data)
  exit 0
end

results = data['results'] || []
if results.empty?
  warn Color.c(Color::RED, "E: No actual package found for '#{query}'")
  # Fuzzy suggestion using a shorter query
  short = query[0, [4, query.length].min]
  sug_data = aur_rpc(type: 'search', arg: short)
  if sug_data && (sug_data['results'] || []).any?
    names  = sug_data['results'].map { |p| p['Name'] }
    match  = best_match(query, names)
    puts "   Did you mean: #{Color.c(Color::BOLD, match)}?" if match
  end
  exit 2
end

puts
puts Color.c(Color::CYAN + Color::BOLD,
     "Packages found â #{results.length} package(s) available:")
puts

results.first(50).each_with_index do |pkg, i|
  print_pkg(pkg, i + 1)
end

puts
