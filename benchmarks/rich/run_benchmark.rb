#!/usr/bin/ruby
# Copyright 2023, Christopher Dilks
# Subject to the terms in the LICENSE file found in the top-level directory.

require 'optparse'
require 'ostruct'

###################################
# constants:
IdealTheta    = 23.5 # [degrees]
IdealEnergy   = 20.0 # [GeV]
IdealParticle = 'pi+'
###################################

# setup
# ---------------------------------------------------

# default opt
opt = OpenStruct.new
opt.evgen         = ''
opt.ana_only      = false
opt.sim_file      = 'sim.edm4hep.root'
opt.rec_file      = 'rec.edm4hep.root'
opt.ana_file      = 'ana.edm4hep.root'
opt.run_sim       = true
opt.run_rec       = true
opt.run_ana       = true
opt.num_events    = 10
opt.benchmark_exe = 'benchmark_rich_reconstruction'
opt.algos         = Array.new
opt.plots         = Array.new
opt.verbosity     = 0
opt.dry_run       = false

# available event generation modes
avail_evgens = [
  'idealAngle',
  'minTheta',
  'maxTheta',
]

# parse options
OptionParser.new do |o|
  o.banner = "USAGE: #{$0} [OPTIONS]..."
  o.separator ''
  o.separator 'required options, one of either:'.upcase
  o.separator ''
  o.on("-b", "--benchmark-only", "Run only the analysis benchmark") { |a| opt.ana_only=true }
  o.separator ''
  o.on("-e", "--evgen [EVGEN_MODE]", "Event generation mode, one of:") do |a|
    unless avail_evgens.include? a
      $stderr.puts "ERROR: unknown event generation mode '#{a}'"
      exit 1
    end
    opt.evgen = a
  end
  avail_evgens.each{ |it| o.separator ' '*40+it }
  o.separator ''
  o.separator 'optional options:'.upcase
  o.separator ''
  o.on("--sim-file [FILE]", "simulation file name",     "default = #{opt.sim_file}") { |a| opt.sim_file=a }
  o.on("--rec-file [FILE]", "reconstruction file name", "default = #{opt.rec_file}") { |a| opt.rec_file=a }
  o.on("--ana-file [FILE]", "analysis file name",       "default = #{opt.ana_file}") { |a| opt.ana_file=a }
  o.separator ''
  o.on("--[no-]run-sim", "simulation on/off",         "default = #{opt.run_sim ? 'on' : 'off'}") { |a| opt.run_sim=a }
  o.on("--[no-]run-rec", "reconstruction on/off",     "default = #{opt.run_rec ? 'on' : 'off'}") { |a| opt.run_rec=a }
  o.on("--[no-]run-ana", "analysis benchmark on/off", "default = #{opt.run_ana ? 'on' : 'off'}") { |a| opt.run_ana=a }
  o.separator ''
  o.on("-n", "--num-events [NUM_EVENTS]", Integer, "Number of events", "default = #{opt.num_events}") { |a| opt.num_events=a }
  o.on("-a", "--algos [ALGORITHMS]...", Array, "List of analysis algorithms to run; default = all",
       "delimit by commas, no spaces",
       "for more info, run:  #{opt.benchmark_exe}") { |a| opt.algos=a }
  o.on("-p", "--plots [PLOTS]...",      Array, "List of plots to draw", 
       "delimit by commas, no spaces",
       "default = all") { |a| opt.plots=a }
  o.on("-x", "--benchmark-exe [EXECUTABLE]", "benchmark executable",
       "default = #{opt.benchmark_exe} (from $PATH)") { |a| opt.benchmark_exe=a}
  o.separator ''
  o.on("-v", "--verbose", "Increase verbosity (-vv for more verbose)") { |a| opt.verbosity+=1 }
  o.on("-d", "--dry-run", "Dry run (just print commands)") { |a| opt.dry_run=true }
  o.separator ''
  o.on_tail("-h", "--help", "Show this message") do
    puts o
    exit 2
  end
end.parse!(ARGV.length>0 ? ARGV : ['--help'])

# print options
puts 'settings: {'.upcase
opt.each_pair { |k,v| puts "#{k.to_s.rjust(20)} => #{v}" }
puts '}'

# check for required options
if opt.evgen=='' and opt.ana_only==false
  $stderr.puts "ERROR: required options have not been set"
  $stderr.puts "run '#{$0} --help' for guidance"
  exit 1
end

# get compact file
if ENV['DETECTOR_PATH'].nil? or ENV['DETECTOR_CONFIG'].nil?
  $stderr.puts "ERROR: unknown DETECTOR_PATH or DETECTOR_CONFIG"
  exit 1
end
compact_file = "#{ENV['DETECTOR_PATH']}/#{ENV['DETECTOR_CONFIG']}.xml"


# helper functions
# ---------------------------------------------------
def theta2xyz(theta)
  rad = theta * Math::PI / 180
  [ Math.sin(rad), 0.0, Math.cos(rad) ]
end

# fixed angle particle gun
evgen_fixed_angle = Proc.new do |theta, energy, particle|
  [
    "npsim",
    "--runType batch",
    "--compactFile #{compact_file}",
    "--outputFile #{opt.sim_file}",
    "--part.userParticleHandler=''",
    "--enableGun",
    "--numberOfEvents #{opt.num_events}",
    "--gun.particle #{particle}",
    "--gun.energy #{energy}*GeV",
    "--gun.direction (#{theta2xyz(theta).join ", "})",
  ]
end


# define event generator command
# ---------------------------------------------------
evgen_cmd = Array.new
case opt.evgen
when 'idealAngle'
  evgen_cmd = evgen_fixed_angle.call IdealTheta, IdealEnergy, IdealParticle
else
  exit 1 unless opt.ana_only
end


# define reconstruction command
# ---------------------------------------------------
output_collections = [
  "DRICHHits",
  "MCParticles",
  "DRICHRawHits",
  "DRICHRawHitsAssociations",
  "DRICHAerogelTracks",
  "DRICHGasTracks",
  "DRICHAerogelIrtCherenkovParticleID",
  "DRICHGasIrtCherenkovParticleID",
  "DRICHMergedIrtCherenkovParticleID",
]
recon_cmd = [
  'eicrecon',
  "-Ppodio:output_include_collections=\"#{output_collections.join ','}\"",
  '-Pjana:nevents="0"',
  '-Pjana:debug_plugin_loading="1"',
  '-Pacts:MaterialMap="calibrations/materials-map.cbor"',
  "-Ppodio:output_file=\"#{opt.rec_file}\"",
  opt.sim_file,
]


# define analysis benchmark command
# ---------------------------------------------------
analysis_cmd = [
  opt.benchmark_exe,
  "-i #{opt.rec_file}",
  "-o #{opt.ana_file}",
]
analysis_cmd.append "-a #{opt.algos.join ' '}" if opt.algos.size > 0
analysis_cmd.append '-' + 'v'*opt.verbosity if opt.verbosity > 0

# execute commands
# ---------------------------------------------------

exe = Proc.new do |cmd_args, name|
  cmd = cmd_args.join ' '
  puts "#{name} command:".upcase
  cmd_args.each_with_index do |arg,i|
    line = i==0 ? '' : '  '
    line += arg
    line += ' \\' unless i+1==cmd_args.size
    puts line
  end
  unless opt.dry_run
    puts '-'*50
    puts "#{name} execution:".upcase
    system cmd or raise "#{name} failed!"
  end
  puts '-'*50
end

puts '-'*50
unless opt.ana_only
  exe.call evgen_cmd, 'event generator' if opt.run_sim
  exe.call recon_cmd, 'reconstruction'  if opt.run_rec
end
if opt.ana_only or opt.run_ana
  exe.call analysis_cmd, 'benchmark analysis'
end
