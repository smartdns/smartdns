/*************************************************************************
 *
 * Copyright (C) 2018-2025 Ruilin Peng (Nick) <pymumu@gmail.com>.
 *
 * smartdns is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * smartdns is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "gtest/gtest.h"

#include <arpa/inet.h>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <string>
#include <unistd.h>
#include <vector>

#include "dns_client/client_quic.h"
#include "smartdns/dns_conf.h"
#include "smartdns/lib/stringutil.h"
#include "smartdns/util.h"

class ClientQUIC : public ::testing::Test
{
  protected:
	std::string temp_dir_;
	int saved_save_fail_packet_{0};
	char saved_save_fail_packet_dir_[DNS_MAX_PATH]{};

	void SetUp() override
	{
		saved_save_fail_packet_ = dns_conf.dns_save_fail_packet;
		safe_strncpy(saved_save_fail_packet_dir_, dns_conf.dns_save_fail_packet_dir,
					 sizeof(saved_save_fail_packet_dir_));

		char tmpl[] = "/tmp/smartdns-quic-test-XXXXXX";
		char *dir = mkdtemp(tmpl);
		ASSERT_NE(dir, nullptr);
		temp_dir_ = dir;
	}

	void TearDown() override
	{
		dns_conf.dns_save_fail_packet = saved_save_fail_packet_;
		safe_strncpy(dns_conf.dns_save_fail_packet_dir, saved_save_fail_packet_dir_,
					 sizeof(dns_conf.dns_save_fail_packet_dir));

		if (!temp_dir_.empty()) {
			DIR *dp = opendir(temp_dir_.c_str());
			if (dp != nullptr) {
				struct dirent *entry = nullptr;
				while ((entry = readdir(dp)) != nullptr) {
					if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
						continue;
					}
					std::string path = temp_dir_ + "/" + entry->d_name;
					unlink(path.c_str());
				}
				closedir(dp);
			}
			rmdir(temp_dir_.c_str());
		}
	}

	static void InitServerAndQuery(struct dns_server_info *server_info, struct dns_query_struct *query,
								   struct dns_conn_stream *conn_stream)
	{
		memset(server_info, 0, sizeof(*server_info));
		server_info->type = DNS_SERVER_QUIC;
		server_info->in.sin_family = AF_INET;
		server_info->in.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		server_info->in.sin_port = htons(853);
		server_info->ai_addrlen = sizeof(server_info->in);

		memset(query, 0, sizeof(*query));
		query->sid = 0x1234;

		memset(conn_stream, 0, sizeof(*conn_stream));
		conn_stream->query = query;
		conn_stream->server_info = server_info;
	}
};

TEST_F(ClientQUIC, trailing_bytes_do_not_overflow_fail_packet_save)
{
	struct dns_server_info server_info;
	struct dns_query_struct query;
	struct dns_conn_stream conn_stream;
	InitServerAndQuery(&server_info, &query, &conn_stream);

	dns_conf.dns_save_fail_packet = 1;
	safe_strncpy(dns_conf.dns_save_fail_packet_dir, temp_dir_.c_str(), sizeof(dns_conf.dns_save_fail_packet_dir));

	/* 2-byte RFC 9250 length prefix declaring 13-byte invalid DNS message + 10,000 trailing bytes */
	const unsigned char bad_dns[13] = {
		0x00, 0x00, 0x81, 0x80, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3f,
	};
	const int trailing_len = 10000;
	const int total_len = 2 + (int)sizeof(bad_dns) + trailing_len;
	ASSERT_LE(total_len, DNS_TCP_BUFFER);

	unsigned short net_len = htons(sizeof(bad_dns));
	memcpy(conn_stream.recv_buff.data, &net_len, sizeof(net_len));
	memcpy(conn_stream.recv_buff.data + 2, bad_dns, sizeof(bad_dns));
	memset(conn_stream.recv_buff.data + 2 + sizeof(bad_dns), 'A', trailing_len);
	conn_stream.recv_buff.len = total_len;

	EXPECT_EQ(_dns_client_process_recv_quic(&server_info, &conn_stream), -1);

	/* Verify the saved packet file recorded only the 13-byte declared DNS payload */
	DIR *dp = opendir(temp_dir_.c_str());
	ASSERT_NE(dp, nullptr);
	std::string saved_file;
	struct dirent *entry = nullptr;
	while ((entry = readdir(dp)) != nullptr) {
		if (strstr(entry->d_name, ".packet") != nullptr) {
			saved_file = temp_dir_ + "/" + entry->d_name;
			break;
		}
	}
	closedir(dp);
	ASSERT_FALSE(saved_file.empty());

	FILE *fp = fopen(saved_file.c_str(), "rb");
	ASSERT_NE(fp, nullptr);
	std::vector<char> content(4096, 0);
	size_t nread = fread(content.data(), 1, content.size() - 1, fp);
	fclose(fp);
	ASSERT_GT(nread, 0U);
	EXPECT_NE(strstr(content.data(), "packet-len: 13\n"), nullptr);
}

TEST_F(ClientQUIC, valid_response_with_trailing_bytes_decodes_prefix_length_only)
{
	struct dns_server_info server_info;
	struct dns_query_struct query;
	struct dns_conn_stream conn_stream;
	InitServerAndQuery(&server_info, &query, &conn_stream);

	const unsigned char dns_payload[] = {
		0x00, 0x00, 0x81, 0x80, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x01, 'a',  0x03, 'c',  'o',  'm',  0x00, 0x00, 0x01, 0x00, 0x01,
	};
	const int trailing_len = 10000;
	unsigned short net_len = htons(sizeof(dns_payload));
	memcpy(conn_stream.recv_buff.data, &net_len, sizeof(net_len));
	memcpy(conn_stream.recv_buff.data + 2, dns_payload, sizeof(dns_payload));
	memset(conn_stream.recv_buff.data + 2 + sizeof(dns_payload), 'B', trailing_len);
	conn_stream.recv_buff.len = 2 + (int)sizeof(dns_payload) + trailing_len;

	EXPECT_EQ(_dns_client_process_recv_quic(&server_info, &conn_stream), 0);
	EXPECT_EQ(conn_stream.recv_buff.data[2], 0x12);
	EXPECT_EQ(conn_stream.recv_buff.data[3], 0x34);
}

TEST_F(ClientQUIC, partial_and_invalid_length_prefix_handling)
{
	struct dns_server_info server_info;
	struct dns_query_struct query;
	struct dns_conn_stream conn_stream;
	InitServerAndQuery(&server_info, &query, &conn_stream);

	/* len == 0 -> need more data */
	conn_stream.recv_buff.len = 0;
	errno = 0;
	EXPECT_EQ(_dns_client_process_recv_quic(&server_info, &conn_stream), 1);
	EXPECT_EQ(errno, EAGAIN);

	/* len == 1 -> need more data */
	conn_stream.recv_buff.data[0] = 0x00;
	conn_stream.recv_buff.len = 1;
	errno = 0;
	EXPECT_EQ(_dns_client_process_recv_quic(&server_info, &conn_stream), 1);
	EXPECT_EQ(errno, EAGAIN);

	/* msg_len == 0 -> reject */
	unsigned short net_len = htons(0);
	memcpy(conn_stream.recv_buff.data, &net_len, sizeof(net_len));
	conn_stream.recv_buff.len = 2;
	EXPECT_EQ(_dns_client_process_recv_quic(&server_info, &conn_stream), -1);

	/* msg_len >= DNS_IN_PACKSIZE -> reject */
	net_len = htons(DNS_IN_PACKSIZE);
	memcpy(conn_stream.recv_buff.data, &net_len, sizeof(net_len));
	conn_stream.recv_buff.len = DNS_TCP_BUFFER;
	EXPECT_EQ(_dns_client_process_recv_quic(&server_info, &conn_stream), -1);

	/* msg_len > available -> need more data */
	net_len = htons(32);
	memcpy(conn_stream.recv_buff.data, &net_len, sizeof(net_len));
	conn_stream.recv_buff.len = 10;
	errno = 0;
	EXPECT_EQ(_dns_client_process_recv_quic(&server_info, &conn_stream), 1);
	EXPECT_EQ(errno, EAGAIN);
}

TEST_F(ClientQUIC, dns_packet_save_rejects_invalid_and_oversized_packets)
{
	std::vector<unsigned char> oversized(10000, 0x42);

	EXPECT_EQ(dns_packet_save(nullptr, "client", "127.0.0.1", oversized.data(), 13), -1);
	EXPECT_EQ(dns_packet_save(temp_dir_.c_str(), "client", "127.0.0.1", nullptr, 13), -1);
	EXPECT_EQ(dns_packet_save(temp_dir_.c_str(), "client", "127.0.0.1", oversized.data(), 0), -1);
	EXPECT_EQ(dns_packet_save(temp_dir_.c_str(), "client", "127.0.0.1", oversized.data(), -1), -1);
	EXPECT_EQ(dns_packet_save(temp_dir_.c_str(), "client", "127.0.0.1", oversized.data(), (int)oversized.size()), -1);
	EXPECT_EQ(dns_packet_save(temp_dir_.c_str(), "client", "127.0.0.1", oversized.data(), 13), 0);
}
