# frozen_string_literal: true

# JONA fork: JONA's build of the X (JONA_X) in the simulator. Its screens, and the name and pictures
# JONA's board server sends in /api/display's "jona" object (src/jona_board.cpp, src/jona_screens.cpp),
# with the checks the independent review of j1 (2026-12-07) asked for: F1, F2, F4 and F6. Every screen
# it reaches is saved in out/artifacts/jona/, to look at.
#
#   ENVS=JONA_X bundle exec rspec spec/jona
RSpec.describe "JONA's build of the X", env: "JONA_X" do
  let(:mock) { TrmnlSim::MockTrmnl.new }

  after { mock.close }

  # What JONA's board server answers: a white page, the owner's name, and the two pictures
  def jona_answer(image: "page", **screens)
    screens = { id: "s1", offline: "#{mock.device_url}/jona/offline.png",
                setup: "#{mock.device_url}/jona/setup.png" }.merge(screens)
    { image:, refresh_rate: 300, jona: { name: "Mitch", screens: } }
  end

  def serve_jona
    mock.set_png("page", ->(_x, _y) { 1 })
    mock.set_file("/jona/offline.png", "image/png", JonaX.png(JonaX.offline_level))
    mock.set_file("/jona/setup.png", "image/png", JonaX.png(JonaX.setup_level))
    mock.display = jona_answer
  end

  # A wake on its timer, and the sleep after it
  def timer_wake(sim)
    sim.wake
    sim.wait(state: "deep_sleep", timeout: 240, settle_ms: 200)
  end

  it "shows JONA's screens, keeps the server's pictures, and forgets them after a reset" do
    serve_jona
    JonaX.sim(erase: true) do |s|
      # 1. Unboxed: JONA's setup screen, in text (no pictures yet)
      JonaX.unbox(s)
      expect(JonaX.ink(JonaX.shot(s, "1-setup-screen-text"))).to be > 0

      # 2. Set up on JONA's server: the page, then both pictures in the same wake, and the name
      s.portal_connect(TrmnlX::SSID_24, "password", server: mock.device_url)
      mock.wait_for_request("/jona/setup.png", timeout: 240)
      s.wait(console: /JONA: offline and setup pictures kept/, timeout: 240)
      s.wait(state: "deep_sleep", timeout: 240, settle_ms: 200)
      TrmnlX.skip_touchbar_tutorial(s)
      JonaX.shot(s, "2-page")
      prefs = s.preferences
      expect(prefs["jona_name"]).to eq("Mitch")
      expect(prefs["jona_scr_id"]).to eq("s1")
      expect(prefs["jona_srv"]).to start_with(mock.device_url)

      # 3. The loading screen a tap shows while a new page downloads (held back 5 s), with the X's
      #    battery icon (review F6)
      mock.set_png("page2", ->(_x, _y) { 1 })
      mock.display = jona_answer(image: "page2")
      mock.set_fault("/images/*", delay: 5, times: 1)
      c = s.status["console_total"]
      TrmnlX.next_screen(s)
      s.wait(console: /display_show_image end/, since: c, timeout: 90)
      loading = nil
      s.pause { loading = Screen.gray_rows(s.screenshot(File.join(JonaX::SHOTS, "3-loading-screen.png"))) }
      expect(JonaX.ink(loading)).to be > 0
      expect(JonaX.ink(Screen.gray_rows(s.screenshot(region: JonaX::BATTERY_ICON)))).to be > 0
      s.wait(state: "deep_sleep", timeout: 240, settle_ms: 200)
      mock.clear_faults

      # 4. Wi-Fi & Settings from the touch menu: the kept setup picture, and the name on the setup page
      TrmnlX.ask_to_open_portal(s)
      TrmnlX.menu_tap(s, "left", /Back -> Open Wi-Fi & Settings/)
      s.touch("center", ms: 150)
      s.wait(portal: true, timeout: 240)
      expect(s).to show_image(JonaX.expected(JonaX.setup_level), tolerance: 64)
      JonaX.shot(s, "4-setup-picture")
      code, body = s.portal_request("/device-settings")
      expect(code).to eq(200)
      expect(JSON.parse(body)["jona_name"]).to eq("Mitch")
      s.portal_connect(TrmnlX::SSID_24, "password", server: mock.device_url)
      s.wait(state: "deep_sleep", timeout: 240, settle_ms: 200)

      # 5. No Wi-Fi: on the 12th failed wake, the kept offline picture in place of the Wi-Fi message
      s.set_wifi(false)
      (1..12).each do |attempt|
        s.wake
        s.wait(console: /WIFI connection failed! Retry count: #{attempt}\b/, timeout: 240)
        s.wait(state: "deep_sleep", timeout: 240, settle_ms: 200)
      end
      expect(s).to show_image(JonaX.expected(JonaX.offline_level), tolerance: 64)
      JonaX.shot(s, "5-offline-picture")
      s.set_wifi(true)
      timer_wake(s)

      # 6. A picture that does not decode is not kept (review F1): the kept pair stays
      png = JonaX.png(JonaX.setup_level)
      mock.set_file("/jona/broken.png", "image/png", png.byteslice(0, png.bytesize / 2))
      mock.display = jona_answer(id: "s2", setup: "#{mock.device_url}/jona/broken.png")
      c = s.status["console_total"]
      timer_wake(s)
      s.wait(console: /JONA: picture does not decode; not kept/, since: c, timeout: 60)
      expect(s.preferences["jona_scr_id"]).to eq("s1")

      # 7. A picture on another host is not fetched (review F4)
      mock.display = jona_answer(id: "s3", setup: "#{mock.device_url}.example.org/jona/setup.png")
      c = s.status["console_total"]
      timer_wake(s)
      s.wait(console: /JONA: picture not on the board's server; not fetched/, since: c, timeout: 60)
      expect(s.preferences["jona_scr_id"]).to eq("s1")

      # 8. A reset sent by the server: the board forgets the name and pictures (review F2), and its
      #    setup screen is JONA's text again, not the last owner's picture
      mock.display = jona_answer.merge(reset_firmware: true)
      s.wake
      begin
        s.wait(portal: true, timeout: 180)
      rescue TrmnlSim::Error
        JonaX.open_setup_from_dock(s) # back in shipment mode: the dock opens the setup network
      end
      expect(s).not_to show_image(JonaX.expected(JonaX.setup_level), tolerance: 64)
      expect(JonaX.ink(JonaX.shot(s, "6-setup-screen-after-reset"))).to be > 0
      prefs = s.preferences
      expect(prefs.keys & %w[jona_name jona_scr_id jona_srv]).to be_empty
    end
  end
end
