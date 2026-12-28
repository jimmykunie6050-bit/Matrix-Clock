partdown 3
assembly "Matrix clock v2" {
  use stand = part("stand.part")
  use case = part("case.part")
  use socket = part("usb_socket.part")
  use template = part("wall_template.part")

  // The clock hangs on the stand's posts by its keyholes
  joint hung = fixed(stand.hang, case.hang)
  // The socket sits in its pocket in the bottom wall
  joint socket_in = fixed(case.socket_seat, socket.seat)

  // The wall template lies beside the stand
  frame template_spot = place(origin: [0, -190 mm, 0], z: [0, 0, 1], x: [1, 0, 0])
  joint template_down = fixed(template_spot, template.base, same_way: true)

  check no_collisions(sweep: [])
}
