Flood Unblock
=============

This module makes it possible for site administrators to remove ip-adresses from the flood table, or to remove all ip-adresses from the table depending on the event type.

Installation
------------

Install this module using the official Backdrop CMS instructions at https://backdropcms.org/guide/modules.

Grant the "Unblock flood-controlled logins" permission to the roles that need it. It shows IP addresses, so give it to trusted roles only.

Manage the flood table entries under "Administer" -> "Configuration" -> "User Accounts" -> "Flood Unblock".

Bee commands
------------

With [Bee](https://github.com/backdrop-contrib/bee), blocks can be listed and cleared from the command line, which helps when the admin is the one locked out:

- `bee flood-list` lists every flood entry; add `--blocked` for current blocks only.
- `bee flood-unblock jsmith` clears every entry for an account; `bee flood-unblock 203.0.113.5` for an IP address; `bee flood-unblock --all` clears them all.

License
-------

This project is GPL v2 software. See the LICENSE.txt file in this directory for complete text.

Maintainers
-----------

- [Steve Moorhouse (albanycomputers)](https://github.com/albanycomputers)
- Additional maintainers welcomed.


Credits
-------
Ported to Backdrop by:

- herbdool <https://github.com/herbdool>


This module is based on the Flood Unblock module for Drupal--starting at version 7.x-1.5--originally written and maintained by:

- fabianderijk <https://www.drupal.org/u/fabianderijk>

