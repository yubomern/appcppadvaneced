import  http.server
import socketserver


PORT  = 8087 

handler  = http.server.SimpleHTTPRequestHandler 

with socketserver.TCPServer (("",PORT), handler) as httpd :
    print(f"server start  ad {PORT}")
    httpd.serve_forever()
