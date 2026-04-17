#include <unistd.h>
#include <sysexits.h>
#include <signal.h>
#include <math.h>

#include "UDPTCPNetwork.h"

#define DEFAULT_HTTP_PORT 2222
#define DEFAULT_HTTPS_PORT 2223
#define DEFAULT_CERT "./cert.pem"
#define DEFAULT_KEY "./privkey.pem"
#define MAX_CLIENTS 10

int running = 1;

static void sig_int(int);   
int SetupSignals();
std::string GenerateDataSet(JSONParse *jpdata);
std::string GenerateHtmlFile();
std::string GenerateBigHtmlFile(int size);

class SimpleWebServer : public WebServer {
    private:
    protected:
    public:
        int HandleRequest (WebRequestBuffer *requestbuffer, WebServerClient *webclient);
};


int SimpleWebServer::HandleRequest (WebRequestBuffer *requestbuffer, WebServerClient *webclient) {
	if (requestbuffer == NULL || webclient == NULL) return 0;

    std::string request = requestbuffer->GetRequest();
    printf ("SimpleWebServerClient::HandleRequest() Request:%s\n", request.c_str());

    debug ("Recived Headers");
    std::list<WebHeaderLine> hl;
    std::list<WebHeaderLine>::iterator il;
    std::string s;
    hl = requestbuffer->GetHeaders();
    for (il = hl.begin(); il != hl.end(); il++) {
        debug ("'%s' -> '%s' ", il->parameter.c_str(), requestbuffer->GetHeader(il->parameter).c_str());
    }

    if (request.compare ("/") == 0) request = "/index.html";
    if (request.find("/big.html") != std::string::npos) {
        std::string htmlfile = GenerateBigHtmlFile(8*1024*1024);

        if (webclient->SendResponseFileFromMemory(requestbuffer, request, "", 
                    (void*) htmlfile.c_str(), strlen(htmlfile.c_str())) != 1) return 0;
    }
    else if (request.find("/test.html") != std::string::npos) {
        std::string htmlfile = GenerateHtmlFile();

        if (webclient->SendResponseFileFromMemory(requestbuffer, request, "", 
                    (void*) htmlfile.c_str(), strlen(htmlfile.c_str())) != 1) return 0;
    }
    else if (request.find("/getdata") != std::string::npos) {
        std::string response;
        JSONParse data;

        requestbuffer->GetRequestCmdObj(NULL, NULL, &data);
        response = GenerateDataSet(&data);
    
        if (webclient->SendResponseFileFromMemory(requestbuffer, request, "", 
                    (void*) response.c_str(), strlen(response.c_str())) != 1) return 0;
    }
    else
        if (webclient->SendResponseFile(requestbuffer, request, "") != 1) return 0;

    requestbuffer->Clear();
    return 1;
};



int main (int argc, char **argv) {
    SimpleWebServer webserver;

    SetupSignals();

    webserver.SetupPorts(DEFAULT_HTTP_PORT, DEFAULT_HTTPS_PORT);
    webserver.SetupSSL(DEFAULT_KEY, DEFAULT_CERT);

    webserver.Start();
    debug ("http server is running on http://localhost:%d", DEFAULT_HTTP_PORT);
    debug ("https server is running on https://localhost:%d", DEFAULT_HTTPS_PORT);
    running = 1;

    while (running == 1) {
        webserver.Loop();
        usleep (1000);
    }
};


int SetupSignals() {
    if (signal(SIGINT, sig_int) == SIG_ERR) {
        errorexit ("%s:%d could not set signal for SIGINT\n", __FILE__, __LINE__);
        return 0;
    }
    if (signal(SIGTERM, sig_int) == SIG_ERR) {
        errorexit ("%s:%d could not set signal for SIGTERM\n", __FILE__, __LINE__);
        return 0;
    }
    if (signal(SIGHUP, sig_int) == SIG_ERR) {
        errorexit ("%s:%d could not set signal for SIGHUB\n", __FILE__, __LINE__);
        return 0;
    }
    if (signal(SIGUSR1, sig_int) == SIG_ERR) {
        errorexit ("%s:%d could not set signal for SIGHUB\n", __FILE__, __LINE__);
        return 0;
    }
    return 1;
};


static void sig_int(int sig) {
    if (signal (SIGINT, sig_int) == SIG_ERR) errorexit ("could not set up signal SIGINT\n");

    printf ("\n\nSignal Int\n\n");

    running = 0;
}


std::string GenerateHtmlFile() {
    std::string html;
    html = "<html><head><title>Random Text</title></head><body>";
    html += "<p>just some randdom number <b>";
    html += to_string(rand());
    html += "</b>.<p>Return to <a href=\"index.html\">INDEX.HTML</a></body></html>";

    return html;
};



std::string GenerateBigHtmlFile(int size) {
    std::string html;
    int i;
    html = "<html><head><title>Random Big Text</title></head><body>";
    html += "<p>just some randdom number <b>";
    for (i = 0; i < size; i++) {
        html += to_string(rand() % 10);
        if ((i % 100) == 0) html += "<br>\n";
    }
    html += "</b><p>" + to_string(size) + " Bytes of random numbers.<br>";
    html += "</b>.<p>Return to <a href=\"index.html\">INDEX.HTML</a></body></html>";

    return html;
};


std::string GenerateDataSet(JSONParse *jpdata) {
	JSONParse jp;
    std::string text;

    if (! jpdata->GetValueString("oldtext", &text)) text = "no old text";
    else {
        for (int i = 0; i < text.length(); i++) 
            text[i] = toupper(text[i]);
    }

    jp.Clear();

    jp.AddObject("sin", 100*sin((double)time(NULL)*M_2_PI/120.0));
    jp.AddObject("cos", 100*cos((double)time(NULL)*M_2_PI/120.0));
    jp.AddObject("tan", 100*tan((double)time(NULL)*M_2_PI/120.0));
    jp.AddObject("time", (int64_t) time(NULL));
    jp.AddObject("text", text);

	return jp.ToString();
};


