
#include "UDPTCPNetwork.h"

#include <pthread.h>
#include <unistd.h>
#include <time.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <list>


WebRequestBuffer::WebRequestBuffer () {
    buffer_pos_data = -1;
    buffer_size = 0;
    buffer_ptr = NULL;
    buffer_len = 0;
}


WebRequestBuffer::~WebRequestBuffer () {
    if (buffer_ptr) {
        free (buffer_ptr);
        buffer_ptr = NULL;
        buffer_size = 0;
        buffer_len = 0;
        buffer_pos_data = -1;
    }
}


/// @brief add text to buffer
/// @param buffer
/// @param len
/// @return 0 on error, 1 on success
int WebRequestBuffer::AddBuffer (char *buffer, int len) {
    //
    // if needed allocate enought buffer, to the next kB, add 1 for the null termination.
    if (buffer_ptr == NULL || buffer_size <= buffer_len+len) {
        buffer_size = 1024 * (1 + ((buffer_len + len) / 1024));
        if (buffer_ptr == NULL) buffer_ptr = (char*) malloc (buffer_size);
        else                    buffer_ptr = (char*) realloc (buffer_ptr, buffer_size);
    }

    if (buffer_ptr == NULL || buffer_size < buffer_len+len) {
        fprintf (stderr, "%s:%d could not allocate enought memory. buffer_size:%d buffer_len+len:%d \n",
                 __FILE__, __LINE__, buffer_size, buffer_len + len);
        return 0;
    }

    memcpy (buffer_ptr + buffer_len, buffer, len);
    buffer_len += len;
    if (buffer_len >= buffer_size) errorexit ("buffer_size < buffer_len");

    return 1;
};


/// @brief copy the current buffer to the destination, resize destination if needed
/// @brief the buffer includes the header and the data part, use GetData to get only the data part
/// @param dstptr pointer to the destination pointer, in case of a reallocation 
/// @param max    pointer to current allocated size of the pointer
/// @return > 0 - len in bytes of the buffer, = -1 error occured
int WebRequestBuffer::GetBuffer (char **dstptr, int *max) {
    // check: valid pointers
    if (dstptr == NULL || max == NULL) {
        fprintf (stderr, "%s:%d no pointer to buffer or no pointer to a lenght set\n",
                 __FILE__, __LINE__);
        return -1;
    }      

    // check: size and reallocate
    if (*max < buffer_len+1 || *max < 0) {
        *max = (1024*(1+((buffer_len+1)/1024)));
        char *tb = (char*) realloc (*dstptr, (*max));
        *dstptr = tb;
    }

    // check: could alloc memory
    if (*dstptr == NULL) {
        fprintf (stderr, "%s:%d no destination pointer set\n",
                 __FILE__, __LINE__);
        return -1;
    }

    memcpy (*dstptr, buffer_ptr, buffer_len);
    return buffer_len;
};


/// @brief copy the data part of the buffer to the destination, resize destination if needed
/// @param dstptr pointer to the destination pointer, in case of a reallocation 
/// @param max    pointer to current allocated size of the pointer
/// @return > 0 - len in bytes of the buffer, = -1 error occured
int WebRequestBuffer::GetData (char **dstptr, int *max) {
    // check: valid pointers
    if (dstptr == NULL || max == NULL) {
        fprintf (stderr, "%s:%d no pointer to buffer or no pointer to a lenght set\n",
                 __FILE__, __LINE__);
        return -1;
    }      

    // check: size and reallocate
    if (*max < buffer_len+1 || *max < 0) {
        *max = (1024*(1+((buffer_len+1)/1024)));
        char *tb = (char*) realloc (*dstptr, (*max));
        *dstptr = tb;
    }

    // check: could alloc memory
    if (*dstptr == NULL) {
        fprintf (stderr, "%s:%d no destination pointer set\n",
                 __FILE__, __LINE__);
        return -1;
    }

    memcpy (*dstptr, buffer_ptr + buffer_pos_data, buffer_len - buffer_pos_data);
    return buffer_len - buffer_pos_data;
};



/// @brief Check if the Request is Complete. In this case the request_type and the request can
/// @brief be read with GetRequest and GetType(). For a new request Clear() must be called.
/// @brief The request is complete if the header is complete and if the content length is reached (if content length is set).
/// @return 0 . not complete, 1 . request complete
bool WebRequestBuffer::RequestComplete() {
    int i = 0;
    int element = 0;         // 0. Parameter 1. Value 2. Value n
    int line = 0;
    WebHeaderLine hl;

    request = "";
    protocol_version = "HTTP/1.0";
    request_type = WEB_REQUEST_UNSUPPORTED;
    buffer_pos_data = -1;

    if (buffer_ptr == NULL) return false;

    hl.Clear();
    for (i = 0, element = 0; i < buffer_len; i++) {
        //
        // check if line is complete
        if (buffer_ptr[i] == '\n') { 
            if (hl.value.length() == 0 && hl.parameter.length() == 0) {
                buffer_pos_data = i+1;      // save position of first data byte
                break;
            }

            // the first line holds the request type and the location/path.
            if (line == 0) {
                hl.parameter = string_to_upper(hl.parameter);
                if (hl.parameter.compare("GET") == 0) request_type = WEB_REQUEST_GET;
                if (hl.parameter.compare("POST") == 0) request_type = WEB_REQUEST_POST;
                if (hl.parameter.compare("PUT") == 0) request_type = WEB_REQUEST_PUT;
                if (hl.parameter.compare("PATCH") == 0) request_type = WEB_REQUEST_PATCH;
                if (hl.parameter.compare("DELETE") == 0) request_type = WEB_REQUEST_DELETE;
                if (hl.parameter.compare("HEAD") == 0) request_type = WEB_REQUEST_HEAD;
                request = string_to_lower(hl.value);
            }

            headerlines.push_back(hl);
            hl.Clear();
            element = 0;
            line++;
            continue;
        }

        // ignore some elements   -> maybe it is not needed
        else if (strchr ("\t ", buffer_ptr[i]) != NULL) {
            element++;
            if (element > 1) hl.value += buffer_ptr[i];
        }

        // ignore last CR
        else if (buffer_ptr[i] != '\r') {
            if (element == 0) hl.parameter += buffer_ptr[i];
            // first line ignore protocol version
            else if (line > 0 || element == 1) hl.value += buffer_ptr[i];
        }
    }

    // abort if no header end was found, or unsuppoerted request type
    if (buffer_pos_data == -1) return false;
    if (request_type == WEB_REQUEST_UNSUPPORTED) return false;

    // check if content length is set and if the content is complete
    if (request_type == WEB_REQUEST_POST || request_type == WEB_REQUEST_PUT || request_type == WEB_REQUEST_PATCH) {
        std::string cl = GetHeader("Content-Length");
        if (cl.length() == 0) return false;                     // content length is missing, request is not complete
        i = atoi(cl.c_str());
        if (i == 0) return true;                                // no content, request is complete
        if (buffer_len - buffer_pos_data == i) return true;     // content length is reached, request is complete
        return false; 
    }

    return true;    // for GET, DELETE, HEAD there is no content, so the request is complete
}


/// @brief get some information about the complete request
/// @param cmd propably get or set command
/// @param obj object related with this command
/// @param jp some json data
/// @return 
int WebRequestBuffer::GetRequestCmdObj(std::string *cmd, std::string *obj, JSONParse *jp) {
    std::string rq = GetRequest();
    int secslash = 0;

    secslash = rq.find ('/', 1);
    if (cmd != NULL) *cmd = rq.substr(1, secslash-1);
    if (obj != NULL) *obj = rq.substr(secslash+1, std::string::npos);
    if (jp != NULL) {
		if (buffer_pos_data > 0)    (*jp).Set(buffer_ptr+buffer_pos_data);
	    else                        (*jp).Clear();
	}

    return 1;
}


std::string WebRequestBuffer::GetRequest() {
    std::string rq = "";
    char lastc = 0;
    char c = 0;

    //
    // filter out /.  .. ./
    for (int i = 0; i < request.length(); i++) {
        c = request[i];
        if (((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || 
             (c >= 'A' && c <= 'Z') || c == '/' || c == '.' || c == '-' || 
             c == '?' || c == '%' || c == '=' || c == '_') &&
            (!((c == '.' || c == '/' ) && (lastc == '/' || lastc == '.')))) {
                rq += c;
                lastc = c;
        }
    }

    return rq;
}


std::string WebRequestBuffer::GetCookie(std::string name) {
    std::list<WebHeaderLine>::iterator il;
    std::size_t i;
    std::string s;

    //
    // search for coockie line
    for (il = headerlines.begin(); il != headerlines.end(); il++) {
        if (string_to_lower(il->parameter).compare("cookie:") == 0) {
            //
            // search for the correct cookie
            i = il->value.find(name + '=');
            if (i == std::string::npos) continue;
            s = il->value.substr(i, std::string::npos);
            s = s.substr(s.find('=')+1, std::string::npos);
            return s.substr (0, s.find(';'));
        }
    }
    return "";
};


std::string WebRequestBuffer::GetHeader(std::string name) {
    std::list<WebHeaderLine>::iterator il;
    std::size_t i;
    std::string s;

    //
    // search for coockie line
    for (il = headerlines.begin(); il != headerlines.end(); il++) {
        if ((string_to_lower(il->parameter).compare(string_to_lower(name)) == 0) ||
            (string_to_lower(il->parameter).compare(string_to_lower(name) + ':') == 0)) {
            return il->value;
        }
    }
    return "";
};


std::list<WebHeaderLine> WebRequestBuffer::GetHeaders() {
    return headerlines;
};
