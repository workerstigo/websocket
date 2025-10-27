

from flask import Flask, render_template_string
import socket

app = Flask(__name__)

ESP32_IP = "192.168.4.1"  # ESP32 IP
ESP32_PORT = 3333           # TCP port

# HTML 模板，只保留 Motor1 控制
html_template = """
<!doctype html>
<html>
<head>
  <title>Motor1 Control</title>
</head>
<body>
<h1>Motor1 Control</h1>
<button onclick="sendCommand('M1F')">Forward</button>
<button onclick="sendCommand('M1R')">Reverse</button>
<button onclick="sendaCommand('M1S')">Stop</button>
<button onclick="sendCommand('M1T')">Toggle</button>

<script>
function sendCommand(cmd){
  fetch('/control/'+cmd)
}
</script>
</body>
</html>
"""

def send_tcp_command(cmd):
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        s.connect((ESP32_IP, ESP32_PORT))
        s.sendall(cmd.encode())
        s.close()
    except Exception as e:
        print("TCP Error:", e)

@app.route("/")
def index():
    return render_template_string(html_template)

@app.route("/control/<cmd>")
def control(cmd):
    # 只處理 Motor1 指令
    if cmd in ["M1F", "M1R", "M1S", "M1T"]:
        send_tcp_command(cmd)
    return "OK"

if __name__ == "__main__":
    app.run(host="0.0.0.0", port=5000)