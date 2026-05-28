# UDP MIDI Receiver

The **UDP MIDI Receiver** allows you to control your VCV Rack synthesizers using network MIDI messages via UDP. It is perfect for bridging external creative coding environments (Processing, Max/MSP, Python) with VCV Rack.

## Features
- **Network-based:** Listens for incoming UDP packets on a configurable port.
- **CV Outputs:**
  - **1V/Oct:** Pitch (MIDI Note 60 = 0V)
  - **Gate:** Note On/Off (0V or 10V)
  - **Velocity:** Velocity data (0-10V)
  - **CC:** Control Change data (0-10V)
- **Configurable:** Change the listening port via the module's right-click context menu.

## How to use
1. Add the module to your rack.
2. Right-click the module and set your desired **UDP Listen Port** (Default: 8000).
3. Send a CSV-formatted string (StatusByte, Data1, Data2) via UDP to your computer's IP.
   - *Example (Note On C4):* `144,60,127`
4. Connect the outputs to your favorite VCOs and ADSR modules.

## Example (Processing)
```java
import java.net.DatagramSocket;
import java.net.DatagramPacket;
import java.net.InetAddress;

DatagramSocket ds;
InetAddress ip;
int port = 8000; // UDP port for VCV Rack

int currentNote = 60; // Last played MIDI note (60 = C4)

void setup() {
  size(400, 400);
  
  // Initialize UDP socket
  try {
    ds = new DatagramSocket();
    ip = InetAddress.getByName("127.0.0.1"); // Localhost
  } catch (Exception e) {
    e.printStackTrace();
  }
}

void draw() {
  background(35);
  
  // UI Text
  textAlign(CENTER, CENTER);
  fill(255);
  textSize(16);
  text("MIDI UDP TESTER", width/2, 40);
  
  textSize(12);
  fill(200);
  text("Mouse Press: Note On (GATE 10V)", width/2, height/2 - 30);
  text("Mouse Release: Note Off (GATE 0V)", width/2, height/2 - 10);
  text("Mouse Drag (X-Axis): Adjust CC Value", width/2, height/2 + 10);
  
  // Display current state
  fill(100, 200, 255);
  textSize(14);
  text("Last Played Note: " + currentNote, width/2, height - 60);
}

// 1. Mouse Pressed: Send Note On
void mousePressed() {
  // Map Y position to Note (Bottom = Higher Pitch, Range: 48~84)
  currentNote = int(map(mouseY, height, 0, 48, 84)); 
  // Map X position to Velocity (Range: 30~127)
  int velocity = int(map(mouseX, 0, width, 30, 127));
  
  // Format: "StatusByte, Data1, Data2"
  String msg = "144," + currentNote + "," + velocity;
  sendUDP(msg);
}

// 2. Mouse Released: Send Note Off
void mouseReleased() {
  String msg = "128," + currentNote + ",0";
  sendUDP(msg);
}

// 3. Mouse Dragged: Send CC (Control Change)
void mouseDragged() {
  // Map X position to CC Value (Range: 0~127)
  int ccValue = int(map(mouseX, 0, width, 0, 127));
  
  // 176 = CC Status, 1 = Mod Wheel, ccValue = Value
  String msg = "176,1," + ccValue;
  sendUDP(msg);
}

// Function to send UDP string
void sendUDP(String message) {
  try {
    byte[] buffer = message.getBytes();
    DatagramPacket packet = new DatagramPacket(buffer, buffer.length, ip, port);
    ds.send(packet);
    println("Sent to VCV: " + message); // Print to Processing console
  } catch (Exception e) {
    e.printStackTrace();
  }
}
```