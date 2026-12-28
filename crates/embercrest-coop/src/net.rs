use embercrest_core::input::PlayerInputFrame;

/// Non-blocking localhost/LAN UDP transport stub (no-op on WASM).
pub struct CoopNetStub {
    #[cfg(not(target_arch = "wasm32"))]
    socket: Option<std::net::UdpSocket>,
    #[cfg(not(target_arch = "wasm32"))]
    peer_addr: Option<String>,
    is_open: bool,
    is_host: bool,
    port: u16,
    endpoint_label: String,
}

impl Default for CoopNetStub {
    fn default() -> Self {
        Self::new()
    }
}

impl CoopNetStub {
    pub fn new() -> Self {
        Self {
            #[cfg(not(target_arch = "wasm32"))]
            socket: None,
            #[cfg(not(target_arch = "wasm32"))]
            peer_addr: None,
            is_open: false,
            is_host: false,
            port: 0,
            endpoint_label: String::new(),
        }
    }

    #[cfg(not(target_arch = "wasm32"))]
    pub fn bind_host(&mut self, port: u16) -> bool {
        self.close();
        let addr = format!("127.0.0.1:{port}");
        let Ok(sock) = std::net::UdpSocket::bind(&addr) else {
            return false;
        };
        if sock.set_nonblocking(true).is_err() {
            return false;
        }
        let actual_port = sock.local_addr().map(|a| a.port()).unwrap_or(port);
        self.port = actual_port;
        self.is_open = true;
        self.is_host = true;
        self.endpoint_label = format!("127.0.0.1:{actual_port}");
        self.socket = Some(sock);
        true
    }

    #[cfg(target_arch = "wasm32")]
    pub fn bind_host(&mut self, _port: u16) -> bool {
        false
    }

    #[cfg(not(target_arch = "wasm32"))]
    pub fn connect_peer(&mut self, ip: &str, port: u16) -> bool {
        self.close();
        let Ok(sock) = std::net::UdpSocket::bind("127.0.0.1:0") else {
            return false;
        };
        if sock.set_nonblocking(true).is_err() {
            return false;
        }
        let target = format!("{ip}:{port}");
        self.port = port;
        self.is_open = true;
        self.is_host = false;
        self.endpoint_label = target.clone();
        self.peer_addr = Some(target);
        self.socket = Some(sock);
        true
    }

    #[cfg(target_arch = "wasm32")]
    pub fn connect_peer(&mut self, _ip: &str, _port: u16) -> bool {
        false
    }

    #[cfg(not(target_arch = "wasm32"))]
    pub fn send_frame(&self, frame: &PlayerInputFrame) -> bool {
        let (Some(sock), Some(addr)) = (&self.socket, &self.peer_addr) else {
            return false;
        };
        let bytes = frame.serialize();
        sock.send_to(&bytes, addr).is_ok()
    }

    #[cfg(target_arch = "wasm32")]
    pub fn send_frame(&self, _frame: &PlayerInputFrame) -> bool {
        false
    }

    #[cfg(not(target_arch = "wasm32"))]
    pub fn poll_frame(&self) -> Option<PlayerInputFrame> {
        let sock = self.socket.as_ref()?;
        let mut buf = [0u8; 20];
        let (n, _) = sock.recv_from(&mut buf).ok()?;
        if n == 20 {
            Some(PlayerInputFrame::deserialize(&buf))
        } else {
            None
        }
    }

    #[cfg(target_arch = "wasm32")]
    pub fn poll_frame(&self) -> Option<PlayerInputFrame> {
        None
    }

    pub fn close(&mut self) {
        #[cfg(not(target_arch = "wasm32"))]
        {
            self.socket = None;
            self.peer_addr = None;
        }
        self.is_open = false;
        self.is_host = false;
        self.port = 0;
        self.endpoint_label.clear();
    }

    pub fn is_open(&self) -> bool {
        self.is_open
    }

    pub fn is_host(&self) -> bool {
        self.is_host
    }

    pub fn port(&self) -> u16 {
        self.port
    }

    pub fn endpoint_label(&self) -> &str {
        &self.endpoint_label
    }
}
