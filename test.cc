
#include <string.h>
#include <stdlib.h>
#include "UDPTCPNetwork.h"

int main (int argc, char **argv) {
	UDP udp;
	char buffer[256] = "Hallo";

	udp.Listen(12345);
	snprintf (buffer, 256, "ein test, Parameter 0:%s", argv[0]);
	
	udp.Write("www.gulpe.de:12345", buffer, strlen (buffer));

	return 0;
};

