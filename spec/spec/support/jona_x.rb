# frozen_string_literal: true

require "fileutils"

# JONA fork: JONA's build of the TRMNL X (env JONA_X; include/jona_build.h lists what it changes) in the
# simulator, for the specs in spec/jona.
module JonaX
  WIDTH = 1872
  HEIGHT = 1404
  # Where the screenshots go for people to look at (out/artifacts/jona/, uploaded by jona-build)
  SHOTS = File.join(Builds::OUT, "artifacts", "jona")
  # The X's battery icon: 124 x 74, 40 px from the top and right edges (include/display_widgets.h)
  BATTERY_ICON = [WIDTH - 124 - 40, 40, 124, 74].freeze

  module_function

  def build = Builds.for_env("JONA_X")

  # The pictures JONA's board server sends: big digits, so that a screenshot shows which is which.
  def offline_level = TrmnlX.digits("10")
  def setup_level = TrmnlX.digits("20")
  def png(level) = TrmnlSim::Images.png_image(level, WIDTH, HEIGHT)
  def expected(level) = TrmnlSim::Images.expected_gray(level, WIDTH, HEIGHT)

  # A simulated X running JONA's build. trmnl-sim knows the board as TRMNL_X: JONA_X is that board's
  # firmware built with JONA_BUILD.
  def sim(**kw, &block)
    kw = { name: Sims.current_name, mac: TrmnlX::MAC, turbo: Builds::TURBO, memcheck: Builds::MEMCHECK }.merge(kw)
    s = TrmnlSim::Simulator.new("TRMNL_X", build, extra_args: ["--offline"], **kw)
    block ? s.session(&block) : s
  end

  # From an erased flash: the factory flow, shipment mode, then docked, as a customer unboxes it. Leaves
  # it with its setup network open.
  def unbox(sim)
    sim.wait_for_console(/Entering shipment mode light sleep loop/, timeout: 240)
    open_setup_from_dock(sim)
    sim.portal_enable_verbose_logging
  end

  def open_setup_from_dock(sim)
    sim.dock(true)
    sim.wait(portal: true, timeout: 240)
    sim.dock(false)
  end

  # Saves the screen as out/artifacts/jona/<name>.png, once the panel is idle, and returns its rows.
  def shot(sim, name)
    sim.wait(display_idle: true, settle_ms: 300, timeout: 60)
    FileUtils.mkdir_p(SHOTS)
    Screen.gray_rows(sim.screenshot(File.join(SHOTS, "#{name}.png")))
  end

  # Pixels darker than mid-gray in a screenshot's rows (or a region's).
  def ink(rows) = rows.sum { |row| row.count { _1 < 128 } }
end
