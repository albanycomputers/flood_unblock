<?php
/**
 * @file
 * Bee commands for the Flood Unblock module.
 */

/**
 * Implements hook_bee_command().
 */
function flood_unblock_bee_command() {
  return array(
    'flood-list' => array(
      'description' => bt('List flood entries: failed logins, password reset requests and wrong current passwords.'),
      'callback' => 'flood_list_bee_callback',
      'group' => 'users',
      'options' => array(
        'blocked' => array(
          'description' => bt('Only list entries that are blocking someone now.'),
          'short' => 'b',
        ),
      ),
      'bootstrap' => BEE_BOOTSTRAP_FULL,
      'examples' => array(
        'bee flood-list' => bt('List every flood entry still inside its time window.'),
        'bee flood-list --blocked' => bt('List only the current blocks.'),
      ),
    ),
    'flood-unblock' => array(
      'description' => bt('Clear the flood entries for an account or IP address, or all of them.'),
      'callback' => 'flood_unblock_bee_callback',
      'group' => 'users',
      'arguments' => array(
        'who' => bt('An account name or IP address.'),
      ),
      'optional_arguments' => array('who'),
      'options' => array(
        'all' => array(
          'description' => bt('Clear every flood entry for all five user events.'),
        ),
      ),
      'aliases' => array('flun'),
      'bootstrap' => BEE_BOOTSTRAP_FULL,
      'examples' => array(
        'bee flood-unblock jsmith' => bt("Clear every entry for the account 'jsmith'."),
        'bee flood-unblock 203.0.113.5' => bt('Clear every entry for that IP address.'),
        'bee flood-unblock --all' => bt('Clear all user flood entries.'),
      ),
    ),
  );
}

/**
 * Command callback: List flood entries.
 */
function flood_list_bee_callback($arguments, $options) {
  module_load_include('inc', 'flood_unblock', 'flood_unblock.admin');

  $rows = array();
  foreach (_flood_unblock_get_entries() as $entry) {
    if (isset($options['blocked']) && !$entry['blocked']) {
      continue;
    }
    $rows[] = array(
      array('value' => $entry['name']),
      array('value' => $entry['ip']),
      array('value' => $entry['label']),
      array('value' => $entry['count']),
      array('value' => format_date($entry['last'], 'short')),
      array('value' => $entry['lifts'] ? format_date($entry['lifts'], 'short') : ''),
    );
  }

  if (!$rows) {
    bee_message(isset($options['blocked']) ? bt('No one is blocked.') : bt('There are no flood entries.'), 'status');
    return;
  }

  return array(
    array(
      'type' => 'table',
      'variables' => array(
        'header' => array(
          array('value' => bt('Account')),
          array('value' => bt('IP address')),
          array('value' => bt('Type of block')),
          array('value' => bt('Count')),
          array('value' => bt('Last attempt')),
          array('value' => bt('Block lifts')),
        ),
        'rows' => $rows,
      ),
    ),
  );
}

/**
 * Command callback: Clear flood entries.
 */
function flood_unblock_bee_callback($arguments, $options) {
  if (isset($options['all'])) {
    foreach (array_keys(flood_unblock_events()) as $event) {
      flood_unblock_clear_event($event);
    }
    watchdog('flood_unblock', 'Cleared all user flood entries (Bee).');
    bee_message(bt('All user flood entries cleared.'), 'success');
    return;
  }

  if (empty($arguments['who'])) {
    bee_message(bt('Give an account name or IP address, or use --all.'), 'error');
    return;
  }
  $who = $arguments['who'];

  // An account name is tried first, then an IP address.
  $account = user_load_by_name($who);

  module_load_include('inc', 'flood_unblock', 'flood_unblock.admin');
  $cleared = 0;
  foreach (_flood_unblock_get_entries() as $entry) {
    if ($account ? $entry['uid'] == $account->uid : $entry['ip'] === $who) {
      flood_unblock_clear_event($entry['event'], $entry['identifier']);
      $plain = $entry['name'];
      if ($entry['ip'] !== '') {
        $plain = $plain === '' ? $entry['ip'] : $plain . ' (' . $entry['ip'] . ')';
      }
      watchdog('flood_unblock', 'Unblocked %who: %type (Bee).', array('%who' => $plain, '%type' => $entry['label']));
      $cleared++;
    }
  }

  if ($cleared == 1) {
    bee_message(bt('Cleared 1 flood entry for !who.', array('!who' => $who)), 'success');
  }
  elseif ($cleared) {
    bee_message(bt('Cleared !count flood entries for !who.', array('!count' => $cleared, '!who' => $who)), 'success');
  }
  else {
    bee_message(bt('No flood entries found for !who.', array('!who' => $who)), 'status');
  }
}
