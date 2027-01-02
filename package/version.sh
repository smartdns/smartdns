#!/bin/sh
#
# Copyright (C) 2018-2025 Ruilin Peng (Nick) <pymumu@gmail.com>.
#
# smartdns is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# smartdns is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <http://www.gnu.org/licenses/>.

# SmartDNS package version helper.
#
# The main version follows upstream SmartDNS' date-based release version:
#   1.YYYY.MM.DD-HHMM
# The branch version identifies this fork:
#   api-token-0.001
# so a complete version looks like:
#   1.YYYY.MM.DD-HHMM-api-token-0.001
#
# Debian packages strip the leading "1." (see package/debian/make.sh), as
# upstream does. This makes apt compare YYYY.MM.DD-HHMM... against distribution
# packages such as 48.3+dfsg-1; keeping "1." makes apt treat the package as
# 1.x and therefore older than 48.x.

SMARTDNS_BRANCH_VERSION="${SMARTDNS_BRANCH_VERSION:-api-token-0.001}"

smartdns_branch_version()
{
	printf '%s\n' "$SMARTDNS_BRANCH_VERSION"
}

smartdns_package_version()
{
	upstream_version="${1:-1.$(date +"%Y.%m.%d-%H%M")}"
	case "$upstream_version" in
		*-"$SMARTDNS_BRANCH_VERSION")
			printf '%s\n' "$upstream_version"
			;;
		*)
			printf '%s-%s\n' "$upstream_version" "$SMARTDNS_BRANCH_VERSION"
			;;
	esac
}

# Alpine's apk version syntax only allows an optional -r<number> revision
# suffix. Keep the upstream date-based ordering and drop the branch suffix for
# apk packages while ipk/deb packages retain the full branch version.
smartdns_apk_version()
{
	version="${1:-$(smartdns_package_version)}"
	printf '%s\n' "$version" | sed 's/^\(1\.[0-9][0-9.]*\)-\([0-9][0-9]*\).*/\1-r\2/'
}

if [ "${0##*/}" = "version.sh" ]; then
	case "$1" in
		--branch)
			smartdns_branch_version
			exit 0
			;;
		--upstream)
			printf '1.%s\n' "$(date +"%Y.%m.%d-%H%M")"
			exit 0
			;;
		--ver)
			shift
			smartdns_package_version "${1:-}"
			exit 0
			;;
		"")
			smartdns_package_version
			exit 0
			;;
		*)
			smartdns_package_version "$1"
			exit 0
			;;
	esac
fi
