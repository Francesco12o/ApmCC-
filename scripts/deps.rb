#!/usr/bin/env ruby
# deps.rb â ApmCC+ Dependency Resolver Helper
# Author: Francesco12o  License: MIT
#
# Usage: ruby deps.rb <package-name>
# Recursively resolves AUR/pacman dependencies and prints them in install order.
# Called by install.c when --resolve flag is passed.

require 'net/http'
require 'uri'
require 'json'
require 'set'

AUR_RPC = 'https://aur.archlinux.org/rpc/'

module Color
  RESET  = "\e[0m"
  RED    = "\e[1;91m"
  GREEN  = "\e[1;92m"
  YELLOW = "\e[1;93m"
  CYAN   = "\e[1;96m"
  def self.c(code, t) $stdout.isatty ? "#{code}#{t}#{RESET}" : t end
end

def aur_info(name)
  uri = URI(AUR_RPC)
  uri.query = URI.encode_www_form(v: 5, type: 'info', 'arg[]' => name)
  resp = Net::HTTP.get_response(uri)
  return nil unless resp.is_a?(Net::HTTPSuccess)
  data = JSON.parse(resp.body)
  data['results']&.first
rescue
  nil
end

def pacman_installed?(name)
  system("pacman -Q #{name} > /dev/null 2>&1")
end

def pacman_exists?(name)
  system("pacman -Si #{name} > /dev/null 2>&1") ||
    system("pacman -Sg #{name} > /dev/null 2>&1")
end

# Strip version constraints: pkg>=1.0 â pkg
def strip_ver(dep)
  dep.gsub(/[>=<].*/, '').strip
end

# Recursive BFS dependency resolver
def resolve(pkgname, visited = Set.new, order = [])
  return order if visited.include?(pkgname)
  visited.add(pkgname)

  pkg = aur_info(pkgname)
  unless pkg
    warn Color.c(Color::YELLOW, "  [WARN] '#{pkgname}' not found in AUR â may be native")
    return order
  end

  deps = (pkg['Depends'] || []) + (pkg['MakeDepends'] || [])
  deps.map! { |d| strip_ver(d) }.uniq!

  deps.each do |dep|
    next if visited.include?(dep)
    next if pacman_installed?(dep)
    if pacman_exists?(dep)
      puts Color.c(Color::GREEN, "  [native] #{dep}")
      visited.add(dep)
    else
      resolve(dep, visited, order)
    end
  end

  order << pkgname unless order.include?(pkgname)
  order
end

# ââ Main ââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââââ
pkgname = ARGV.first&.strip
if pkgname.nil? || pkgname.empty?
  warn "Usage: deps.rb <package>"
  exit 1
end

puts Color.c(Color::CYAN, "Resolving dependencies for '#{pkgname}' ...")
order = resolve(pkgname)

puts
puts Color.c(Color::GREEN, "Install order:")
order.each_with_index do |p, i|
  puts "  #{i + 1}. #{p}"
end
puts
