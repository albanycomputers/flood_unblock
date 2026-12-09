<?php
/**
 * @file
 * Admin page callbacks for the flood_unblock module.
 */

/**
 * The settings form function.
 *
 * TODO: Clean up this code. It's a bit messy. See list below.
 * - String have to be translatable, and it has to be better then it is now!
 * - Split this function up. It is to complex right now.
 */
function flood_unblock_settings() {
  $entries = _flood_unblock_get_entries();

  $header = array(
    'blocked' => t('Blocked'),
    'type'    => t('Type of block'),
    'count'   => t('Count'),
    'uid'     => t('Account name'),
    'ip'      => t('IP Address'),
    'last'    => t('Last attempt'),
    'lifts'   => t('Block lifts'),
  );

  // Rows are keyed by a hash of event and identifier: the same IP or uid can
  // appear under several events, and the key must not change when the form
  // is rebuilt on submit. The map back to event and identifier stays on the
  // server.
  $options = array();
  $map = array();
  foreach ($entries as $key => $entry) {
    $options[$key] = array(
      'blocked' => $entry['blocked'] ? t('Yes') : '',
      'type'    => check_plain($entry['label']),
      'count'   => $entry['count'],
      'uid'     => $entry['username'],
      'ip'      => check_plain($entry['ip'] . $entry['location']),
      'last'    => format_date($entry['last'], 'short'),
      'lifts'   => $entry['lifts'] ? format_date($entry['lifts'], 'short') : '',
    );
    // Plain text for the log: account name and/or IP address.
    $who = $entry['name'];
    if ($entry['ip'] !== '') {
      $who = $who === '' ? $entry['ip'] : $who . ' (' . $entry['ip'] . ')';
    }
    $map[$key] = array($entry['event'], $entry['identifier'], $who, $entry['label']);
  }

  $form['map'] = array(
    '#type'  => 'value',
    '#value' => $map,
  );

  $prefix = '<p>' . t('Backdrop temporarily blocks:') . '</p><ul>' .
    '<li>' . t('an account after repeated failed logins to it;') . '</li>' .
    '<li>' . t('an IP address after repeated failed logins from it;') . '</li>' .
    '<li>' . t('password reset requests, per account and per IP address, after too many;') . '</li>' .
    '<li>' . t('changes to an account after the current password is entered wrongly too often.') . '</li></ul>' .
    '<p>' . t('The limits are set on the <a href="@url">account settings</a> page.', array('@url' => url('admin/config/people/login'))) . '</p>';

  $form['table'] = array(
    '#type'    => 'tableselect',
    '#header'  => $header,
    '#options' => $options,
    '#empty'   => t('There are no flood entries at this time.'),
    '#prefix'  => $prefix,
  );

  $form['submit'] = array(
    '#type'  => 'submit',
    '#value' => t('Clear flood'),
  );

  if (count($entries) == 0) {
    $form['submit']['#disabled'] = TRUE;
  }

  $form['recent'] = flood_unblock_recent_clears();

  return $form;
}

/**
 * Builds a table of the most recent unblocks, read from the database log.
 *
 * Clearing deletes the flood rows, so the log is the only record of who
 * unblocked whom and when.
 *
 * @param int $limit
 *   How many entries to show.
 *
 * @return array
 *   A render array, or an empty array when Database logging is not enabled.
 */
function flood_unblock_recent_clears($limit = 10) {
  if (!module_exists('dblog')) {
    return array();
  }
  module_load_include('inc', 'dblog', 'dblog.admin');

  $events = db_select('watchdog', 'w')
    ->fields('w', array('wid', 'uid', 'message', 'variables', 'timestamp'))
    ->condition('w.type', 'flood_unblock')
    ->orderBy('w.wid', 'DESC')
    ->range(0, $limit)
    ->execute()
    ->fetchAll();

  $uids = array();
  foreach ($events as $event) {
    $uids[$event->uid] = $event->uid;
  }
  $accounts = $uids ? user_load_multiple($uids) : array();

  $rows = array();
  foreach ($events as $event) {
    $rows[] = array(
      format_date($event->timestamp, 'short'),
      isset($accounts[$event->uid]) ? theme('username', array('account' => $accounts[$event->uid])) : t('Unknown'),
      // Core's formatter: translates with the stored variables, then
      // filter_xss_admin().
      dblog_format_message($event),
    );
  }

  return array(
    '#type' => 'fieldset',
    '#title' => t('Recently unblocked'),
    'table' => array(
      '#theme' => 'table',
      '#header' => array(t('When'), t('By'), t('What')),
      '#rows' => $rows,
      '#empty' => t('Nothing has been unblocked yet.'),
    ),
  );
}

/**
 * The validation function.
 */
function flood_unblock_settings_validate($form, &$form_state) {
  $count = 0;
  foreach ($form_state['values']['table'] as $value) {
    if ($value <> "0") {
      $count++;
    }
  }
  if ($count == 0) {
    form_set_error('', t('Please make a selection.'));
  }
}

/**
 * The submit function.
 */
function flood_unblock_settings_submit($form, &$form_state) {
  $map = $form_state['values']['map'];
  foreach (array_filter($form_state['values']['table']) as $key) {
    if (isset($map[$key])) {
      list($event, $identifier, $who, $label) = $map[$key];
      flood_unblock_clear_event($event, $identifier);
      watchdog('flood_unblock', 'Unblocked %who: %type.', array('%who' => $who, '%type' => $label));
    }
  }
  backdrop_set_message(t('Flood entries cleared.'));
}

/**
 * Generate rows from the entries in the flood table.
 *
 * @return array
 *   Entries in the flood table.
 */
function  _flood_unblock_get_entries() {
  $entries = array();
  $config = config('user.flood');

  foreach (flood_unblock_events() as $event => $info) {
    // Count only attempts inside the event's window, as flood_is_allowed()
    // does. Older rows no longer count towards a block and wait for cron.
    $query = db_select('flood', 'f');
    $query->addField('f', 'identifier');
    $query->addExpression('count(*)', 'count');
    $query->addExpression('MAX(f.timestamp)', 'last');
    $query->condition('f.event', $event);
    $query->condition('f.timestamp', REQUEST_TIME - $config->get($info['window']), '>');
    $query->groupBy('identifier');
    $results = $query->execute();

    $limit = $config->get($info['limit']);
    foreach ($results as $result) {
      $uid = NULL;
      $ip = '';
      if ($info['identifier'] == 'ip') {
        $ip = $result->identifier;
      }
      else {
        // "uid-ip" splits into both parts; a bare uid (always for 'uid'
        // events, and for 'uid-ip' events when flood_uid_only is set) has no
        // IP part.
        $parts = explode('-', $result->identifier, 2);
        $uid = $parts[0];
        $ip = isset($parts[1]) ? $parts[1] : '';
      }

      $location_string = '';
      if ($ip !== '' && function_exists('smart_ip_get_location')) {
        $location = smart_ip_get_location($ip);
        $location_string = sprintf(" (%s %s %s)", $location['city'], $location['region'], $location['country_code']);
      }

      $username = '';
      $name = '';
      if (isset($uid)) {
        $account = user_load($uid);
        $name = $account ? $account->name : t('Deleted user (@uid)', array('@uid' => $uid));
        $username = $account ? l($account->name, 'user/' . $account->uid) : $name;
      }

      // The block lifts when the limit-th most recent attempt leaves the
      // window, as the count then drops below the limit.
      $lifts = NULL;
      if ($result->count >= $limit && $limit > 0) {
        $nth = db_select('flood', 'f')
          ->fields('f', array('timestamp'))
          ->condition('f.event', $event)
          ->condition('f.identifier', $result->identifier)
          ->orderBy('f.timestamp', 'DESC')
          ->range($limit - 1, 1)
          ->execute()
          ->fetchField();
        $lifts = (int) $nth + $config->get($info['window']);
      }

      $entries[md5($event . ' ' . $result->identifier)] = array(
        'event'      => $event,
        'identifier' => $result->identifier,
        'label'      => $info['label'],
        'uid'        => $uid,
        'ip'         => $ip,
        'username'   => $username,
        'name'       => $name,
        'count'      => $result->count,
        'blocked'    => $result->count >= $limit,
        'last'       => (int) $result->last,
        'lifts'      => $lifts,
        'location'   => $location_string,
      );
    }
  }

  // Most recent attempt first.
  uasort($entries, function ($a, $b) {
    return $b['last'] - $a['last'];
  });

  return $entries;
}
